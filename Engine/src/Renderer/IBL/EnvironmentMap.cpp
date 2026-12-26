#include "EnvironmentMap.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Core/Logging/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Conqueror
{
    namespace
    {
        uint32_t s_CubeVAO = 0, s_CubeVBO = 0;
        uint32_t s_QuadVAO = 0, s_QuadVBO = 0;
        uint32_t s_BRDFLUT = 0;
        std::shared_ptr<Shader> s_PrefilterShader;
        std::shared_ptr<Shader> s_SkyShader;
        std::shared_ptr<Shader> s_BRDFShader;

        struct GLStateGuard
        {
            GLint Viewport[4]{};
            GLint Framebuffer{};
            GLboolean DepthTest;
            GLboolean Cull;
            GLboolean Blend;
            GLStateGuard()
            {
                glGetIntegerv(GL_VIEWPORT, Viewport);
                glGetIntegerv(GL_FRAMEBUFFER_BINDING, &Framebuffer);
                DepthTest = glIsEnabled(GL_DEPTH_TEST);
                Cull = glIsEnabled(GL_CULL_FACE);
                Blend = glIsEnabled(GL_BLEND);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_CULL_FACE);
                glDisable(GL_BLEND);
            }
            ~GLStateGuard()
            {
                glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer);
                glViewport(Viewport[0], Viewport[1], Viewport[2], Viewport[3]);
                if (DepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
                if (Cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
                if (Blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
            }
        };

        void EnsureGeometry()
        {
            if (!s_CubeVAO)
            {
                const float v[] = {
                    -1, 1,-1, -1,-1,-1,  1,-1,-1,  1,-1,-1,  1, 1,-1, -1, 1,-1,
                    -1,-1, 1, -1,-1,-1, -1, 1,-1, -1, 1,-1, -1, 1, 1, -1,-1, 1,
                     1,-1,-1,  1,-1, 1,  1, 1, 1,  1, 1, 1,  1, 1,-1,  1,-1,-1,
                    -1,-1, 1, -1, 1, 1,  1, 1, 1,  1, 1, 1,  1,-1, 1, -1,-1, 1,
                    -1, 1,-1,  1, 1,-1,  1, 1, 1,  1, 1, 1, -1, 1, 1, -1, 1,-1,
                    -1,-1,-1, -1,-1, 1,  1,-1,-1,  1,-1,-1, -1,-1, 1,  1,-1, 1 };
                glGenVertexArrays(1, &s_CubeVAO);
                glGenBuffers(1, &s_CubeVBO);
                glBindVertexArray(s_CubeVAO);
                glBindBuffer(GL_ARRAY_BUFFER, s_CubeVBO);
                glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
                glBindVertexArray(0);
            }
            if (!s_QuadVAO)
            {
                const float q[] = { -1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1 };
                glGenVertexArrays(1, &s_QuadVAO);
                glGenBuffers(1, &s_QuadVBO);
                glBindVertexArray(s_QuadVAO);
                glBindBuffer(GL_ARRAY_BUFFER, s_QuadVBO);
                glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
                glBindVertexArray(0);
            }
        }

        const glm::mat4& CaptureProjection()
        {
            static const glm::mat4 p = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
            return p;
        }

        const glm::mat4* CaptureViews()
        {
            static const glm::mat4 views[6] = {
                glm::lookAt(glm::vec3(0.0f), glm::vec3( 1, 0, 0), glm::vec3(0, -1,  0)),
                glm::lookAt(glm::vec3(0.0f), glm::vec3(-1, 0, 0), glm::vec3(0, -1,  0)),
                glm::lookAt(glm::vec3(0.0f), glm::vec3( 0, 1, 0), glm::vec3(0,  0,  1)),
                glm::lookAt(glm::vec3(0.0f), glm::vec3( 0,-1, 0), glm::vec3(0,  0, -1)),
                glm::lookAt(glm::vec3(0.0f), glm::vec3( 0, 0, 1), glm::vec3(0, -1,  0)),
                glm::lookAt(glm::vec3(0.0f), glm::vec3( 0, 0,-1), glm::vec3(0, -1,  0)) };
            return views;
        }

        int MipCount(uint32_t size)
        {
            int mips = 1;
            while (size > 1) { size >>= 1; ++mips; }
            return mips;
        }

        // GL cube face + (u,v) ∈ [-1,1] -> direction (the OpenGL cube map convention)
        glm::vec3 CubeDirection(int face, float u, float v)
        {
            switch (face)
            {
                case 0: return glm::normalize(glm::vec3(1.0f, -v, -u));
                case 1: return glm::normalize(glm::vec3(-1.0f, -v, u));
                case 2: return glm::normalize(glm::vec3(u, 1.0f, v));
                case 3: return glm::normalize(glm::vec3(u, -1.0f, -v));
                case 4: return glm::normalize(glm::vec3(u, -v, 1.0f));
                default: return glm::normalize(glm::vec3(-u, -v, -1.0f));
            }
        }

        // The mip level of ~32 px the ambient light is read from (more than enough for the diffuse)
        uint32_t AmbientLevel(uint32_t resolution, int& level)
        {
            uint32_t size = resolution;
            for (level = 0; size > 32; size >>= 1)
                ++level;
            return size;
        }

        // L2 spherical harmonics of a cube map, summed face by face
        struct AmbientSum
        {
            std::array<glm::vec3, 9> SH{};
            float Weight = 0.0f;
            bool AnyData = false;

            void Add(int face, uint32_t size, const float* pixels)
            {
                for (uint32_t y = 0; y < size; ++y)
                    for (uint32_t x = 0; x < size; ++x)
                    {
                        const float u = 2.0f * (x + 0.5f) / size - 1.0f;
                        const float v = 2.0f * (y + 0.5f) / size - 1.0f;
                        const float temp = 1.0f + u * u + v * v;
                        const float weight = 4.0f / (std::sqrt(temp) * temp);
                        const glm::vec3 d = CubeDirection(face, u, v);
                        const float* p = &pixels[((size_t)y * size + x) * 4];
                        glm::vec3 c(p[0], p[1], p[2]);
                        if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z))
                            continue;
                        c = glm::min(c, glm::vec3(64.0f)); // so that extreme values like the sun do not make the SH ring
                        AnyData = AnyData || c.x != 0.0f || c.y != 0.0f || c.z != 0.0f || p[3] != 0.0f;

                        const float basis[9] = {
                            0.282095f,
                            0.488603f * d.y, 0.488603f * d.z, 0.488603f * d.x,
                            1.092548f * d.x * d.y, 1.092548f * d.y * d.z,
                            0.315392f * (3.0f * d.z * d.z - 1.0f),
                            1.092548f * d.x * d.z, 0.546274f * (d.x * d.x - d.y * d.y) };
                        for (int i = 0; i < 9; ++i)
                            SH[i] += c * basis[i] * weight;
                        Weight += weight;
                    }
            }

            void Finish(std::array<glm::vec3, 9>& out) const
            {
                if (Weight <= 0.0f)
                    return;
                const float norm = 4.0f * glm::pi<float>() / Weight;
                // Cosine lobe convolution (Ramamoorthi & Hanrahan), then /π
                const float band[9] = { glm::pi<float>(), 2.094395f, 2.094395f, 2.094395f, 0.785398f, 0.785398f, 0.785398f, 0.785398f, 0.785398f };
                for (int i = 0; i < 9; ++i)
                    out[i] = SH[i] * norm * band[i] / glm::pi<float>();
            }
        };

        // The GGX samples of one roughness around the normal (view = reflection = normal): x, y, z the light direction in the normal's frame, w the source mip
        // level (filtered importance sampling). They are the same for every pixel: the shader used to compute all of them again in each one. Returns the sum
        // of the weights (z)
        constexpr int kPrefilterSamples = 128;
        float PrefilterSamples(float roughness, float sourceResolution, std::vector<glm::vec4>& samples)
        {
            samples.clear();
            const double a = (double)roughness * roughness, a2 = a * a, pi = glm::pi<double>();
            const double saTexel = 4.0 * pi / (6.0 * sourceResolution * sourceResolution);
            double total = 0.0;
            for (uint32_t i = 0; i < (uint32_t)kPrefilterSamples; ++i)
            {
                uint32_t bits = i;   // Hammersley
                bits = (bits << 16u) | (bits >> 16u);
                bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
                bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
                bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
                bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
                const double x = (double)i / kPrefilterSamples, y = (double)bits * 2.3283064365386963e-10;
                const double phi = 2.0 * pi * x;
                const double cosTheta = std::sqrt((1.0 - y) / (1.0 + (a2 - 1.0) * y)), sinTheta = std::sqrt(std::max(1.0 - cosTheta * cosTheta, 0.0));
                const double lz = 2.0 * cosTheta * cosTheta - 1.0;
                if (lz <= 0.0)
                    continue;
                const double d = cosTheta * cosTheta * (a2 - 1.0) + 1.0;
                const double pdf = a2 / (pi * d * d) / 4.0 + 0.0001;
                const double saSample = 1.0 / (kPrefilterSamples * pdf + 0.0001);
                const double mip = std::max(0.5 * std::log2(saSample / saTexel) + 1.0, 0.0);
                samples.emplace_back((float)(2.0 * cosTheta * sinTheta * std::cos(phi)), (float)(2.0 * cosTheta * sinTheta * std::sin(phi)), (float)lz, (float)mip);
                total += lz;
            }
            return (float)total;
        }
    }

    bool ProceduralSkySettings::operator==(const ProceduralSkySettings& o) const
    {
        auto near3 = [](const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 1e-3f; };
        return near3(glm::normalize(SunDirection), glm::normalize(o.SunDirection)) && near3(SunColor, o.SunColor)
            && std::abs(SunIntensity - o.SunIntensity) < 1e-3f && near3(ZenithColor, o.ZenithColor)
            && near3(HorizonColor, o.HorizonColor) && near3(GroundColor, o.GroundColor)
            && std::abs(Turbidity - o.Turbidity) < 1e-3f && Physical == o.Physical
            && std::abs(Rayleigh - o.Rayleigh) < 1e-3f && std::abs(Mie - o.Mie) < 1e-3f && std::abs(MieAnisotropy - o.MieAnisotropy) < 1e-3f
            && std::abs(Ozone - o.Ozone) < 1e-3f && std::abs(SunDisk - o.SunDisk) < 1e-3f && near3(GroundAlbedo, o.GroundAlbedo);
    }

    bool ProceduralSkySettings::SmallStep(const ProceduralSkySettings& o) const
    {
        auto near1 = [](float a, float b) { return std::abs(a - b) <= 0.1f * std::max(std::max(std::abs(a), std::abs(b)), 0.1f); };
        auto near3 = [](const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 0.1f; };
        return Physical == o.Physical && glm::dot(glm::normalize(SunDirection), glm::normalize(o.SunDirection)) > 0.9848f && near3(SunColor, o.SunColor)
            && near1(SunIntensity, o.SunIntensity) && near3(ZenithColor, o.ZenithColor) && near3(HorizonColor, o.HorizonColor) && near3(GroundColor, o.GroundColor)
            && near1(Turbidity, o.Turbidity) && near1(Rayleigh, o.Rayleigh) && near1(Mie, o.Mie) && near1(MieAnisotropy, o.MieAnisotropy)
            && near1(Ozone, o.Ozone) && near1(SunDisk, o.SunDisk) && near3(GroundAlbedo, o.GroundAlbedo);
    }

    EnvironmentMap::~EnvironmentMap()
    {
        if (m_Prefiltered)
            glDeleteTextures(1, &m_Prefiltered);
        if (m_OwnedSky)
            glDeleteTextures(1, &m_OwnedSky);
        if (m_Work && m_Work->Copy)
            glDeleteBuffers(1, &m_Work->Copy);
    }

    std::shared_ptr<EnvironmentMap> EnvironmentMap::FromCubemap(uint32_t cubemapID, uint32_t resolution)
    {
        if (!cubemapID || resolution == 0)
            return nullptr;

        EnsureGeometry();
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

        // Source mip chain: for both the sky sampling and the filtered importance sampling
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapID);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        auto env = std::shared_ptr<EnvironmentMap>(new EnvironmentMap());
        env->ComputeSH(cubemapID, resolution);
        env->Prefilter(cubemapID, resolution);
        return env;
    }

    uint32_t EnvironmentMap::CreateSky(uint32_t resolution)
    {
        uint32_t sky = 0;
        glGenTextures(1, &sky);
        glBindTexture(GL_TEXTURE_CUBE_MAP, sky);
        glTexStorage2D(GL_TEXTURE_CUBE_MAP, MipCount(resolution), GL_RGBA16F, (GLsizei)resolution, (GLsizei)resolution);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        return sky;
    }

    void EnvironmentMap::DrawSky(const ProceduralSkySettings& settings, uint32_t resolution, int firstFace, int faceCount)
    {
        GLStateGuard guard;
        uint32_t fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, (GLsizei)resolution, (GLsizei)resolution);

        s_SkyShader->Bind();
        s_SkyShader->SetMat4("u_Projection", CaptureProjection());
        s_SkyShader->SetFloat3("u_SunDirection", glm::normalize(settings.SunDirection));
        s_SkyShader->SetFloat3("u_SunColor", settings.SunColor);
        s_SkyShader->SetFloat("u_SunIntensity", settings.SunIntensity);
        s_SkyShader->SetFloat3("u_ZenithColor", settings.ZenithColor);
        s_SkyShader->SetFloat3("u_HorizonColor", settings.HorizonColor);
        s_SkyShader->SetFloat3("u_GroundColor", settings.GroundColor);
        s_SkyShader->SetFloat("u_Turbidity", settings.Turbidity);
        s_SkyShader->SetInt("u_Physical", settings.Physical ? 1 : 0);
        s_SkyShader->SetFloat("u_Rayleigh", settings.Rayleigh);
        s_SkyShader->SetFloat("u_Mie", settings.Mie);
        s_SkyShader->SetFloat("u_MieG", std::clamp(settings.MieAnisotropy, 0.0f, 0.98f));
        s_SkyShader->SetFloat("u_Ozone", settings.Ozone);
        s_SkyShader->SetFloat("u_SunDiskScale", std::max(settings.SunDisk, 0.0f));
        s_SkyShader->SetFloat3("u_GroundAlbedo", settings.GroundAlbedo);

        glBindVertexArray(s_CubeVAO);
        for (int face = firstFace; face < firstFace + faceCount; ++face)
        {
            s_SkyShader->SetMat4("u_View", CaptureViews()[face]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, m_OwnedSky, 0);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
        glBindVertexArray(0);
        glDeleteFramebuffers(1, &fbo);
    }

    std::shared_ptr<EnvironmentMap> EnvironmentMap::StartProceduralSky(const ProceduralSkySettings& settings, uint32_t resolution)
    {
        EnsureGeometry();
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
        if (!s_SkyShader)
            s_SkyShader = Shader::Create("Engine/src/Shaders/3D/IBL/ProceduralSky.cqsh");
        if (!s_SkyShader || !s_SkyShader->IsValid())
            return nullptr;
        auto env = std::shared_ptr<EnvironmentMap>(new EnvironmentMap());
        env->m_OwnedSky = CreateSky(resolution);
        env->m_Work = std::make_unique<Work>();
        env->m_Work->Settings = settings;
        env->m_Work->Resolution = resolution;
        return env;
    }

    std::shared_ptr<EnvironmentMap> EnvironmentMap::FromProceduralSky(const ProceduralSkySettings& settings, uint32_t resolution)
    {
        auto env = StartProceduralSky(settings, resolution);
        if (!env)
            return nullptr;
        env->m_Work.reset();
        {
            CQ_PROFILE_SAMPLE("Sky Map.Draw", Rendering);
            CQ_PROFILE_GPU("Sky Map: draw");
            env->DrawSky(settings, resolution, 0, 6);
            glBindTexture(GL_TEXTURE_CUBE_MAP, env->m_OwnedSky);
            glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        }
        {
            CQ_PROFILE_SAMPLE("Sky Map.Reflections", Rendering);
            CQ_PROFILE_GPU("Sky Map: reflections");
            env->Prefilter(env->m_OwnedSky, resolution);
        }
        {
            // Last: it waits for the GPU, which has the reflections to work on meanwhile
            CQ_PROFILE_SAMPLE("Sky Map.Ambient", Rendering);
            CQ_PROFILE_GPU("Sky Map: ambient");
            env->ComputeSH(env->m_OwnedSky, resolution);
        }
        return env;
    }

    // The pieces: 0-2 the sky, two faces each; 3 its mips, the copy for the ambient light and the sharpest reflection level; 4-6 the next level (three
    // quarters of the samples), two faces each; 7 the other levels; 8 the ambient light, from the copy made five pieces before
    float EnvironmentMap::Continue(float pieces)
    {
        if (!m_Work)
            return 0.0f;
        CQ_PROFILE_SAMPLE("Sky Map.Piece", Rendering);
        CQ_PROFILE_GPU("Sky Map: piece");
        Work& w = *m_Work;
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
        for (w.Credit += pieces; w.Credit >= 1.0f && w.Next <= 8; w.Credit -= 1.0f, ++w.Next)
        {
            if (w.Next < 3)
                DrawSky(w.Settings, w.Resolution, w.Next * 2, 2);
            else if (w.Next == 3)
            {
                GLint previous = 0;
                glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &previous);
                glBindTexture(GL_TEXTURE_CUBE_MAP, m_OwnedSky);
                glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
                int level = 0;
                const uint32_t size = AmbientLevel(w.Resolution, level);
                const GLsizeiptr faceBytes = (GLsizeiptr)size * size * 4 * sizeof(float);
                // glReadPixels, not glGetTexImage: Mesa waits for the GPU in that one even with a buffer. The other graphics systems have no such copy (GLEmu):
                // they read the level with the last piece
                if (RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL)
                {
                    GLStateGuard guard;
                    uint32_t fbo = 0;
                    glGenFramebuffers(1, &fbo);
                    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                    glGenBuffers(1, &w.Copy);
                    glBindBuffer(GL_PIXEL_PACK_BUFFER, w.Copy);
                    glBufferData(GL_PIXEL_PACK_BUFFER, faceBytes * 6, nullptr, GL_STREAM_READ);
                    glPixelStorei(GL_PACK_ALIGNMENT, 1);
                    for (int face = 0; face < 6; ++face)
                    {
                        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, m_OwnedSky, level);
                        glReadPixels(0, 0, (GLsizei)size, (GLsizei)size, GL_RGBA, GL_FLOAT, (void*)(uintptr_t)(faceBytes * face));
                    }
                    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                    glDeleteFramebuffers(1, &fbo);
                }
                CreatePrefiltered(w.Resolution);
                PrefilterLevel(m_OwnedSky, w.Resolution, 0, 0, 6);
                glBindTexture(GL_TEXTURE_CUBE_MAP, (GLuint)previous);
            }
            else if (w.Next < 7)
                PrefilterLevel(m_OwnedSky, w.Resolution, 1, (w.Next - 4) * 2, 2);
            else if (w.Next == 7)
                for (int mip = 2; mip < m_PrefilteredMips; ++mip)
                    PrefilterLevel(m_OwnedSky, w.Resolution, mip, 0, 6);
            else if (!w.Copy)
                ComputeSH(m_OwnedSky, w.Resolution);
            else
            {
                int level = 0;
                const uint32_t size = AmbientLevel(w.Resolution, level);
                std::vector<float> pixels((size_t)size * size * 4 * 6);
                glBindBuffer(GL_PIXEL_PACK_BUFFER, w.Copy);
                glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)(pixels.size() * sizeof(float)), pixels.data());
                glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                AmbientSum sum;
                for (int face = 0; face < 6; ++face)
                    sum.Add(face, size, &pixels[(size_t)size * size * 4 * face]);
                sum.Finish(m_SH);
            }
        }
        const float left = 9.0f - (float)w.Next;
        if (left <= 0.0f)
        {
            if (w.Copy)
                glDeleteBuffers(1, &w.Copy);
            m_Work.reset();
        }
        return left;
    }

    void EnvironmentMap::RetrySH() const
    {
        // Web + WebGPU: the first read returns zero and the request is queued; every call reads the last
        // completed result
        auto* self = const_cast<EnvironmentMap*>(this);
        if (self->ComputeSH(m_SHSource, m_SHResolution))
            m_SHRetries = 0;
        else if (--m_SHRetries == 0)
            CQ_CORE_WARN("EnvironmentMap: sky read-back returned no data, ambient light (SH) stays black");
    }

    bool EnvironmentMap::ComputeSH(uint32_t cubemapID, uint32_t resolution)
    {
        int level = 0;
        const uint32_t size = AmbientLevel(resolution, level);
        AmbientSum sum;
        std::vector<float> pixels((size_t)size * size * 4);

        // May be retried mid-frame (RetrySH): the cube binding of the active unit is restored
        GLint prevCube = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &prevCube);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapID);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        for (int face = 0; face < 6; ++face)
        {
            glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, GL_RGBA, GL_FLOAT, pixels.data());
            sum.Add(face, size, pixels.data());
        }

        glBindTexture(GL_TEXTURE_CUBE_MAP, (GLuint)prevCube);
#if defined(__EMSCRIPTEN__)
        // The WebGPU read-back is asynchronous in the browser: with no data (all zero) retry on the next frames (at most ~4
        // seconds)
        if (!sum.AnyData && RendererAPI::GetBackend() == RendererAPI::Backend::WebGPU)
        {
            if (m_SHRetries == 0)
            {
                m_SHRetries = 240;
                m_SHSource = cubemapID;
                m_SHResolution = resolution;
            }
            return false;
        }
#endif
        sum.Finish(m_SH);
        return true;
    }

    void EnvironmentMap::Prefilter(uint32_t cubemapID, uint32_t resolution)
    {
        CreatePrefiltered(resolution);
        for (int mip = 0; mip < m_PrefilteredMips; ++mip)
            PrefilterLevel(cubemapID, resolution, mip, 0, 6);
    }

    void EnvironmentMap::CreatePrefiltered(uint32_t resolution)
    {
        if (!s_PrefilterShader)
            s_PrefilterShader = Shader::Create("Engine/src/Shaders/3D/IBL/Prefilter.cqsh");
        if (!s_PrefilterShader || !s_PrefilterShader->IsValid())
            return;

        const uint32_t size = std::clamp<uint32_t>(resolution, 32u, 256u);
        m_PrefilteredMips = std::min(MipCount(size), 7);

        glGenTextures(1, &m_Prefiltered);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_Prefiltered);
        glTexStorage2D(GL_TEXTURE_CUBE_MAP, m_PrefilteredMips, GL_RGBA16F, (GLsizei)size, (GLsizei)size);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, m_PrefilteredMips - 1);
    }

    void EnvironmentMap::PrefilterLevel(uint32_t cubemapID, uint32_t resolution, int mip, int firstFace, int faceCount)
    {
        if (!m_Prefiltered)
            return;
        GLStateGuard guard;
        uint32_t fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        s_PrefilterShader->Bind();
        s_PrefilterShader->SetMat4("u_Projection", CaptureProjection());
        s_PrefilterShader->SetInt("u_Environment", 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapID);

        const uint32_t size = std::clamp<uint32_t>(resolution, 32u, 256u), mipSize = std::max(1u, size >> mip);
        glViewport(0, 0, (GLsizei)mipSize, (GLsizei)mipSize);
        const float roughness = (float)mip / (float)std::max(1, m_PrefilteredMips - 1);
        int count = 0;   // 0: the source itself
        if (roughness >= 0.001f)
        {
            static std::vector<glm::vec4> s_Samples;
            const float total = PrefilterSamples(roughness, (float)resolution, s_Samples);
            count = (int)s_Samples.size();
            s_Samples.resize(kPrefilterSamples, glm::vec4(0.0f));
            s_PrefilterShader->SetMat4Array("u_Samples", reinterpret_cast<const glm::mat4*>(s_Samples.data()), kPrefilterSamples / 4);
            s_PrefilterShader->SetFloat("u_TotalWeight", std::max(total, 1e-4f));
        }
        s_PrefilterShader->SetInt("u_SampleCount", count);

        glBindVertexArray(s_CubeVAO);
        for (int face = firstFace; face < firstFace + faceCount; ++face)
        {
            s_PrefilterShader->SetMat4("u_View", CaptureViews()[face]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, m_Prefiltered, mip);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
        glBindVertexArray(0);
        glDeleteFramebuffers(1, &fbo);
    }

    uint32_t EnvironmentMap::GetBRDFLUT()
    {
        if (s_BRDFLUT)
            return s_BRDFLUT;

        EnsureGeometry();
        if (!s_BRDFShader)
            s_BRDFShader = Shader::Create("Engine/src/Shaders/3D/IBL/BRDFLut.cqsh");
        if (!s_BRDFShader || !s_BRDFShader->IsValid())
            return 0;

        constexpr int kSize = 256;
        glGenTextures(1, &s_BRDFLUT);
        glBindTexture(GL_TEXTURE_2D, s_BRDFLUT);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RG16F, kSize, kSize);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        GLStateGuard guard;
        uint32_t fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_BRDFLUT, 0);
        glViewport(0, 0, kSize, kSize);
        s_BRDFShader->Bind();
        glBindVertexArray(s_QuadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glDeleteFramebuffers(1, &fbo);
        return s_BRDFLUT;
    }

    void EnvironmentMap::ReleaseBRDFLUT()
    {
        if (s_BRDFLUT) { glDeleteTextures(1, &s_BRDFLUT); s_BRDFLUT = 0; }
    }

    void EnvironmentMap::Shutdown()
    {
        ReleaseBRDFLUT();
        if (s_CubeVAO) { glDeleteVertexArrays(1, &s_CubeVAO); glDeleteBuffers(1, &s_CubeVBO); s_CubeVAO = s_CubeVBO = 0; }
        if (s_QuadVAO) { glDeleteVertexArrays(1, &s_QuadVAO); glDeleteBuffers(1, &s_QuadVBO); s_QuadVAO = s_QuadVBO = 0; }
        s_PrefilterShader.reset();
        s_SkyShader.reset();
        s_BRDFShader.reset();
    }
}
