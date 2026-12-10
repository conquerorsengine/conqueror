#include "OpenGLCubemap.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include "Core/Logging/Log.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/RHI/VertexArray.h"
#include "Renderer/RHI/Buffer.h"

#include <glad/glad.h>
#include <stb_image.h>
#include <stb_image_resize2.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Renderer/StbFlip.h"

namespace Conqueror
{
    OpenGLCubemap::OpenGLCubemap(const std::string& equirectangularPath, uint32_t resolution)
        : m_Width(resolution), m_Height(resolution), m_Path(equirectangularPath)
    {
        ConvertEquirectangularToCubemap(equirectangularPath, resolution);
    }

    OpenGLCubemap::OpenGLCubemap(const std::string faces[6])
    {
        // Path: the first face (it becomes the .cqcubemap with SetPath when coming from a Cubemap asset); nullptr: an
        // empty cube (reflection probe)
        m_Path = faces ? faces[0] : std::string();
        LoadFromFaces(faces);
    }

    OpenGLCubemap::~OpenGLCubemap()
    {
        glDeleteTextures(1, &m_RendererID);
    }

    void OpenGLCubemap::Bind(uint32_t slot) const
    {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_RendererID);
    }

    void OpenGLCubemap::Unbind() const
    {
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    }

    namespace
    {
        // A cube map from a panorama is also created in the middle of a frame (SceneSetSkybox in a script's Start: while the scene's
        // framebuffer is bound). The conversion binds its own framebuffer, viewport, program and vertex array; the GL state belonging to
        // the caller is put back as it was. It used to be left at framebuffer 0 and a 512x512 viewport: Play's first frame was drawn
        // empty (black), TAA wrote this frame into the history and faded the image in from black over ~3 seconds (the Archviz template)
        struct CaptureStateGuard
        {
            GLint DrawFramebuffer{}, ReadFramebuffer{}, Renderbuffer{}, Viewport[4]{}, Program{}, VertexArray{}, ArrayBuffer{};
            GLint ActiveTexture{}, Texture2D{}, TextureCube{};
            GLboolean DepthTest{}, DepthMask{}, Cull{}, Blend{}, Scissor{}, StencilTest{};
            GLboolean ColorMask[4]{};
            CaptureStateGuard()
            {
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &DrawFramebuffer);
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &ReadFramebuffer);
                glGetIntegerv(GL_RENDERBUFFER_BINDING, &Renderbuffer);
                glGetIntegerv(GL_VIEWPORT, Viewport);
                glGetIntegerv(GL_CURRENT_PROGRAM, &Program);
                glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &VertexArray);
                glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &ArrayBuffer);
                glGetIntegerv(GL_ACTIVE_TEXTURE, &ActiveTexture);
                glActiveTexture(GL_TEXTURE0);
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &Texture2D);
                glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &TextureCube);
                DepthTest = glIsEnabled(GL_DEPTH_TEST);
                glGetBooleanv(GL_DEPTH_WRITEMASK, &DepthMask);
                glGetBooleanv(GL_COLOR_WRITEMASK, ColorMask);
                Cull = glIsEnabled(GL_CULL_FACE);
                Blend = glIsEnabled(GL_BLEND);
                Scissor = glIsEnabled(GL_SCISSOR_TEST);
                StencilTest = glIsEnabled(GL_STENCIL_TEST);
                // The conversion writes the whole of every face: so the previous draw's scissor / blend / cull / mask settings do
                // not interfere with it
                glDisable(GL_SCISSOR_TEST);
                glDisable(GL_BLEND);
                glDisable(GL_CULL_FACE);
                glDisable(GL_STENCIL_TEST);
                glDisable(GL_DEPTH_TEST);
                glDepthMask(GL_TRUE);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            }
            ~CaptureStateGuard()
            {
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)DrawFramebuffer);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)ReadFramebuffer);
                glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)Renderbuffer);
                glViewport(Viewport[0], Viewport[1], Viewport[2], Viewport[3]);
                glUseProgram((GLuint)Program);
                glBindVertexArray((GLuint)VertexArray);
                glBindBuffer(GL_ARRAY_BUFFER, (GLuint)ArrayBuffer);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, (GLuint)Texture2D);
                glBindTexture(GL_TEXTURE_CUBE_MAP, (GLuint)TextureCube);
                glActiveTexture((GLenum)ActiveTexture);
                if (DepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
                glDepthMask(DepthMask);
                glColorMask(ColorMask[0], ColorMask[1], ColorMask[2], ColorMask[3]);
                if (Cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
                if (Blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
                if (Scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
                if (StencilTest) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
            }
        };
    }

    void OpenGLCubemap::ConvertEquirectangularToCubemap(const std::string& path, uint32_t resolution)
    {
        const CaptureStateGuard stateGuard;
        // Load the HDR texture
        const StbFlipScope stbFlip(true);
        int width, height, channels;
        // Always ask for 3 channels: PNG/JPGs with an alpha channel (RGBA) shifted the rows in a GL_RGB
        // upload
        float* data = stbi_loadf(path.c_str(), &width, &height, &channels, 3);

        if (!data)
        {
            CQ_CORE_ERROR("Failed to load HDR image: {0}", path);
            return;
        }

        CQ_CORE_INFO("Loaded HDR: {0} ({1}x{2}, {3} channels)", path, width, height, channels);

        // HDR skies come in relative units (the mean may be 0.5 or 50). Unreal solves this with auto
        // exposure; here at load time they are scaled so the area-weighted median brightness is ~0.45 (0.25
        // fixed the horizon but darkened the sky too much). Since the sky and the ambient light produced
        // from it are scaled together, the scene stays consistent; fine tuning is done with Skybox Exposure
        // in the Lighting panel. LDR (PNG/JPG) images stay as they are.
        if (stbi_is_hdr(path.c_str()) && width > 0 && height > 0)
        {
            const int step = std::max(1, (int)std::sqrt((double)width * height / 200000.0));
            std::vector<std::pair<float, float>> samples;   // (brightness, area weight)
            samples.reserve((size_t)(width / step + 1) * (height / step + 1));
            double totalWeight = 0.0;
            for (int y = 0; y < height; y += step)
            {
                const float latitude = ((y + 0.5f) / height - 0.5f) * 3.14159265f;
                const float w = std::cos(latitude);
                for (int x = 0; x < width; x += step)
                {
                    const float* px = data + ((size_t)y * width + x) * 3;
                    const float lum = 0.2126f * px[0] + 0.7152f * px[1] + 0.0722f * px[2];
                    if (std::isfinite(lum))
                    {
                        samples.emplace_back(lum, w);
                        totalWeight += w;
                    }
                }
            }
            std::sort(samples.begin(), samples.end());
            double acc = 0.0;
            float median = 0.0f;
            for (const auto& [lum, w] : samples)
            {
                acc += w;
                if (acc >= totalWeight * 0.5) { median = lum; break; }
            }
            if (median > 1e-6f)
            {
                m_SourceScale = std::clamp(0.45f / median, 1e-4f, 1e4f);
                const size_t count = (size_t)width * height * 3;
                for (size_t i = 0; i < count; ++i)
                    data[i] *= m_SourceScale;
                CQ_CORE_INFO("Skybox normalized: median luminance {0:.3f} -> x{1:.3f}", median, m_SourceScale);
            }
        }

        // RGB16F holds at most 65504: in sunny HDRs (puresky) the sun pixels overflow to infinity, the filtered
        // ambient light becomes NaN and the whole scene looks black. The values are clamped (the sun still stays
        // very bright), NaNs are dropped.
        {
            const size_t count = (size_t)width * height * 3;
            for (size_t i = 0; i < count; ++i)
                data[i] = std::isfinite(data[i]) ? std::clamp(data[i], 0.0f, 20000.0f) : 0.0f;
        }

        // Create the equirectangular texture
        uint32_t hdrTexture;
        glGenTextures(1, &hdrTexture);
        glBindTexture(GL_TEXTURE_2D, hdrTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, data);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);

        // Create the cubemap
        glGenTextures(1, &m_RendererID);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_RendererID);
        for (uint32_t i = 0; i < 6; i++)
        {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, resolution, resolution, 0, GL_RGB, GL_FLOAT, nullptr);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        // The projection and view matrices
        glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
        glm::mat4 captureViews[] = {
            glm::lookAt(glm::vec3(0.0f), glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
            glm::lookAt(glm::vec3(0.0f), glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
            glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
            glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
            glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
            glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
        };

        // Load the conversion shader
        auto conversionShader = Shader::Create("Engine/src/Shaders/3D/EquirectangularToCubemap.cqsh");
        conversionShader->Bind();
        conversionShader->SetInt("u_EquirectangularMap", 0);
        conversionShader->SetMat4("u_Projection", captureProjection);

        // Create the cube mesh
        float cubeVertices[] = {
            -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,   1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
            -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f,  1.0f, -1.0f,
            -1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f
        };

        uint32_t cubeVAO, cubeVBO;
        glGenVertexArrays(1, &cubeVAO);
        glGenBuffers(1, &cubeVBO);
        glBindVertexArray(cubeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices), cubeVertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

        // Create the framebuffer
        uint32_t captureFBO, captureRBO;
        glGenFramebuffers(1, &captureFBO);
        glGenRenderbuffers(1, &captureRBO);
        glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
        glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, resolution, resolution);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRBO);

        // Convert the equirectangular to the cubemap
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrTexture);

        glViewport(0, 0, resolution, resolution);
        glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
        for (uint32_t i = 0; i < 6; i++)
        {
            conversionShader->SetMat4("u_View", captureViews[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, m_RendererID, 0);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glBindVertexArray(cubeVAO);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // Cleanup
        glDeleteTextures(1, &hdrTexture);
        glDeleteVertexArrays(1, &cubeVAO);
        glDeleteBuffers(1, &cubeVBO);
        glDeleteFramebuffers(1, &captureFBO);
        glDeleteRenderbuffers(1, &captureRBO);

        CQ_CORE_INFO("Cubemap created from HDR: {0}x{1}", resolution, resolution);
    }

    void OpenGLCubemap::LoadFromFaces(const std::string faces[6])
    {
        const CaptureStateGuard stateGuard;   // may be created in the middle of a frame: the caller's texture bindings are kept
        glGenTextures(1, &m_RendererID);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_RendererID);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        if (!faces)
        {
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            return;
        }

        // Faces: HDR (float) or LDR (sRGB); if the sizes differ they are scaled to the largest square size, a missing
        // face becomes grey
        struct Face
        {
            std::vector<float> Hdr;
            std::vector<unsigned char> Ldr;
            int W = 0, H = 0;
        };
        Face loaded[6];
        const StbFlipScope stbFlip(false);   // cube faces start from the top in the OpenGL convention
        int size = 0;
        for (int i = 0; i < 6; ++i)
        {
            if (faces[i].empty())
                continue;
            int w = 0, h = 0, c = 0;
            if (stbi_is_hdr(faces[i].c_str()))
            {
                if (float* data = stbi_loadf(faces[i].c_str(), &w, &h, &c, 4))
                {
                    loaded[i].Hdr.assign(data, data + (size_t)w * h * 4);
                    stbi_image_free(data);
                }
            }
            else if (unsigned char* data = stbi_load(faces[i].c_str(), &w, &h, &c, 4))
            {
                loaded[i].Ldr.assign(data, data + (size_t)w * h * 4);
                stbi_image_free(data);
            }
            if (w <= 0 || h <= 0)
            {
                CQ_CORE_ERROR("Cubemap face failed to load: {0}", faces[i]);
                continue;
            }
            loaded[i].W = w;
            loaded[i].H = h;
            size = std::max(size, std::max(w, h));
        }
        size = std::clamp(size > 0 ? size : 4, 4, 4096);
        m_Width = m_Height = (uint32_t)size;
        for (int i = 0; i < 6; ++i)
        {
            Face& f = loaded[i];
            std::vector<float> rgba((size_t)size * size * 4, 0.5f);
            for (size_t k = 3; k < rgba.size(); k += 4)
                rgba[k] = 1.0f;
            if (f.W > 0)
            {
                std::vector<float> src((size_t)f.W * f.H * 4);
                if (!f.Hdr.empty())
                    src = f.Hdr;
                else
                    for (size_t k = 0; k < src.size(); ++k)
                    {
                        // sRGB -> linear (the sky at the correct brightness in the HDR flow)
                        const float v = f.Ldr[k] / 255.0f;
                        src[k] = (k % 4 == 3) ? v : (v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f));
                    }
                if (f.W == size && f.H == size)
                    rgba = std::move(src);
                else
                    stbir_resize_float_linear(src.data(), f.W, f.H, 0, rgba.data(), size, size, 0, STBIR_RGBA);
            }
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGBA16F, size, size, 0, GL_RGBA, GL_FLOAT, rgba.data());
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    }
}
