#include "ExactDepth.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/Renderer.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Core/Profiling/FrameProfiler.h"

#include <glad/glad.h>
#include <memory>
#include <algorithm>

namespace Conqueror
{
    namespace
    {
        std::shared_ptr<Shader> s_RangeShader;
        std::shared_ptr<Shader> s_WideShader;   // ExactDepthWide.cqsh: s_RangeShader's modes 1 / 2 for the radius 2 (none: s_RangeShader draws them)
        bool s_RangeFailed = false;
        uint32_t s_EmptyVAO = 0;

        bool EnsureRangeShader()
        {
            if (s_RangeFailed)
                return false;
            if (!s_RangeShader)
            {
                s_RangeShader = Shader::Create("Engine/src/Shaders/PostProcess/ExactDepthRange.cqsh");
                if (!s_RangeShader || !s_RangeShader->IsValid())
                {
                    s_RangeShader.reset();
                    s_RangeFailed = true;
                    return false;
                }
                s_WideShader = Shader::Create("Engine/src/Shaders/PostProcess/ExactDepthWide.cqsh");
                if (s_WideShader && !s_WideShader->IsValid())
                    s_WideShader.reset();
                glGenVertexArrays(1, &s_EmptyVAO);
            }
            return true;
        }

        // The GL state the two passes touch, put back at the end of the scope
        struct StateGuard
        {
            GLint Draw = 0;
            GLint Viewport[4] = { 0, 0, 0, 0 };
            GLboolean DepthTest = GL_FALSE, Scissor = GL_FALSE, Blend = GL_FALSE, Cull = GL_FALSE, OffsetFill = GL_FALSE, DepthMask = GL_TRUE;
            GLint DepthFunc = GL_LESS;
            GLint PolygonMode[2] = { GL_FILL, GL_FILL };
            GLint Program = 0;
            // The texture units the range pass uses (0, 1): the caller's bindings are restored
            GLint ActiveUnit = GL_TEXTURE0;
            GLint UnitTexture[2] = { 0, 0 };

            StateGuard()
            {
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &Draw);
                glGetIntegerv(GL_VIEWPORT, Viewport);
                DepthTest = glIsEnabled(GL_DEPTH_TEST);
                Scissor = glIsEnabled(GL_SCISSOR_TEST);
                Blend = glIsEnabled(GL_BLEND);
                Cull = glIsEnabled(GL_CULL_FACE);
                OffsetFill = glIsEnabled(GL_POLYGON_OFFSET_FILL);
                glGetBooleanv(GL_DEPTH_WRITEMASK, &DepthMask);
                glGetIntegerv(GL_DEPTH_FUNC, &DepthFunc);
                glGetIntegerv(GL_POLYGON_MODE, PolygonMode);
                glGetIntegerv(GL_CURRENT_PROGRAM, &Program);
                glGetIntegerv(GL_ACTIVE_TEXTURE, &ActiveUnit);
                for (int u = 0; u < 2; ++u)
                {
                    glActiveTexture((GLenum)(GL_TEXTURE0 + u));
                    glGetIntegerv(GL_TEXTURE_BINDING_2D, &UnitTexture[u]);
                }
                glActiveTexture((GLenum)ActiveUnit);
            }
            ~StateGuard()
            {
                const auto set = [](GLenum what, GLboolean on) { if (on) glEnable(what); else glDisable(what); };
                glBindTextureUnit(0, (GLuint)UnitTexture[0]);
                glBindTextureUnit(1, (GLuint)UnitTexture[1]);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)Draw);
                glViewport(Viewport[0], Viewport[1], Viewport[2], Viewport[3]);
                glDepthFunc((GLenum)DepthFunc);
                glDepthMask(DepthMask);
                glPolygonMode(GL_FRONT_AND_BACK, (GLenum)PolygonMode[0]);
                set(GL_DEPTH_TEST, DepthTest);
                set(GL_SCISSOR_TEST, Scissor);
                set(GL_BLEND, Blend);
                set(GL_CULL_FACE, Cull);
                set(GL_POLYGON_OFFSET_FILL, OffsetFill);
                glUseProgram((GLuint)Program);
            }
            StateGuard(const StateGuard&) = delete;
            StateGuard& operator=(const StateGuard&) = delete;
        };
    }

    void ExactDepth::ShutdownShared()
    {
        s_RangeShader.reset();
        s_WideShader.reset();
        if (s_EmptyVAO)
        {
            glDeleteVertexArrays(1, &s_EmptyVAO);
            s_EmptyVAO = 0;
        }
        s_RangeFailed = false;
    }

    ExactDepth::~ExactDepth()
    {
        Release();
    }

    void ExactDepth::Release()
    {
        if (m_DepthFramebuffer) glDeleteFramebuffers(1, &m_DepthFramebuffer);
        if (m_RangeFramebuffer) glDeleteFramebuffers(1, &m_RangeFramebuffer);
        if (m_WideFramebuffer) glDeleteFramebuffers(1, &m_WideFramebuffer);
        if (m_Wide) glDeleteTextures(1, &m_Wide);
        if (m_WideTmpFramebuffer) glDeleteFramebuffers(1, &m_WideTmpFramebuffer);
        if (m_WideTmp) glDeleteTextures(1, &m_WideTmp);
        if (m_Depth) glDeleteTextures(1, &m_Depth);
        if (m_Range) glDeleteTextures(1, &m_Range);
        if (m_Share) glDeleteTextures(1, &m_Share);
        m_Depth = m_DepthFramebuffer = m_Range = m_RangeFramebuffer = m_Share = m_Wide = m_WideFramebuffer = m_WideTmp = m_WideTmpFramebuffer = 0;
        m_Width = m_Height = 0;
        m_Failed = false;
    }

    bool ExactDepth::EnsureTargets(uint32_t width, uint32_t height)
    {
        if (m_DepthFramebuffer && m_Width == width && m_Height == height)
            return true;
        if (m_Failed && m_Width == width && m_Height == height)
            return false;
        Release();
        m_Width = width;
        m_Height = height;
        GLint maxSize = 4096;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        if ((GLint)(width * m_Factor) > maxSize || (GLint)(height * m_Factor) > maxSize)
        {
            m_Failed = true;
            return false;
        }
        glCreateTextures(GL_TEXTURE_2D, 1, &m_Depth);
        glTextureStorage2D(m_Depth, 1, GL_DEPTH_COMPONENT32F, (GLsizei)(width * m_Factor), (GLsizei)(height * m_Factor));
        glTextureParameteri(m_Depth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(m_Depth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        // The edge texel repeats beyond the image (the grid's 2 x 2 reads around a pixel at the edge)
        glTextureParameteri(m_Depth, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_Depth, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_Depth, GL_TEXTURE_COMPARE_MODE, GL_NONE);
        glCreateFramebuffers(1, &m_DepthFramebuffer);
        glNamedFramebufferTexture(m_DepthFramebuffer, GL_DEPTH_ATTACHMENT, m_Depth, 0);
        glNamedFramebufferDrawBuffer(m_DepthFramebuffer, GL_NONE);
        glNamedFramebufferReadBuffer(m_DepthFramebuffer, GL_NONE);
        if (glCheckNamedFramebufferStatus(m_DepthFramebuffer, GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            Release();
            m_Width = width;
            m_Height = height;
            m_Failed = true;
            return false;
        }
        return true;
    }

    bool ExactDepth::EnsureRangeTargets()
    {
        if (m_RangeFramebuffer)
            return true;
        const uint32_t width = m_Width, height = m_Height;
        auto texture = [&](uint32_t& tex, GLenum format) {
            glCreateTextures(GL_TEXTURE_2D, 1, &tex);
            glTextureStorage2D(tex, 1, format, (GLsizei)width, (GLsizei)height);
            glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(tex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(tex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        };
        auto colorTarget = [&](uint32_t& tex, uint32_t& fb, GLenum format) {
            texture(tex, format);
            glCreateFramebuffers(1, &fb);
            glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, tex, 0);
        };
        colorTarget(m_Range, m_RangeFramebuffer, GL_RG32F);
        texture(m_Share, GL_R32F);
        glNamedFramebufferTexture(m_RangeFramebuffer, GL_COLOR_ATTACHMENT1, m_Share, 0);
        const GLenum rangeBuffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glNamedFramebufferDrawBuffers(m_RangeFramebuffer, 2, rangeBuffers);
        colorTarget(m_Wide, m_WideFramebuffer, GL_RG32F);
        colorTarget(m_WideTmp, m_WideTmpFramebuffer, GL_RG32F);
        if (glCheckNamedFramebufferStatus(m_RangeFramebuffer, GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE
            || glCheckNamedFramebufferStatus(m_WideFramebuffer, GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE
            || glCheckNamedFramebufferStatus(m_WideTmpFramebuffer, GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            Release();
            m_Width = width;
            m_Height = height;
            m_Failed = true;
            return false;
        }
        return true;
    }

    void ExactDepth::DrawRange(const glm::mat4& projection, int neighbourhoodRadius)
    {
        CQ_PROFILE_GPU("Exact Range");
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_RangeFramebuffer);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
        s_RangeShader->Bind();
        s_RangeShader->SetInt("u_Mode", 0);
        s_RangeShader->SetInt("u_Factor", m_Factor);
        s_RangeShader->SetFloat2("u_ProjZ", ProjZ(projection));
        glBindTextureUnit(0, m_Depth);
        glBindTextureUnit(1, 0);   // u_RangeIn: the target itself must not stay bound (feedback loop)
        s_RangeShader->SetInt("u_Depth", 0);
        s_RangeShader->SetInt("u_RangeIn", 1);
        glBindVertexArray(s_EmptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        Renderer::GetStats().DrawCalls++;
        if (neighbourhoodRadius > 0)
        {
            // (2 r + 1)^2 nearest / farthest: first horizontal, then vertical
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_WideTmpFramebuffer);
            const auto& wide = neighbourhoodRadius == 2 && s_WideShader ? s_WideShader : s_RangeShader;
            if (wide == s_WideShader)
            {
                wide->Bind();
                wide->SetInt("u_RangeIn", 1);
            }
            else
                wide->SetInt("u_Radius", std::min(neighbourhoodRadius, 5));
            wide->SetInt("u_Mode", 1);
            glBindTextureUnit(1, m_Range);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_WideFramebuffer);
            wide->SetInt("u_Mode", 2);
            glBindTextureUnit(1, m_WideTmp);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            Renderer::GetStats().DrawCalls += 2;
        }
        glBindVertexArray(0);
    }

    bool ExactDepth::RenderRange(const glm::mat4& projection, int neighbourhoodRadius)
    {
        if (!m_DepthFramebuffer || !EnsureRangeShader())
            return false;
        const StateGuard state;
        if (!EnsureRangeTargets())
            return false;
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        DrawRange(projection, neighbourhoodRadius);
        return true;
    }

    bool ExactDepth::Render(const void* view, const glm::mat4& viewProj, const glm::mat4& projection, uint32_t width, uint32_t height,
                            int neighbourhoodRadius, bool withRange)
    {
        if (!view || width == 0 || height == 0 || !EnsureTargets(width, height))
            return false;
        if (withRange && (!EnsureRangeShader() || !EnsureRangeTargets()))
            return false;

        const StateGuard state;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_DepthFramebuffer);
        glViewport(0, 0, (GLsizei)(width * m_Factor), (GLsizei)(height * m_Factor));
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        // Clearing the bound framebuffer: the GL emulation layer (Vulkan / Direct3D back end) does not support the DSA clear
        // (glClearNamedFramebufferfv), the call was ignored and the depth of earlier frames stayed (the old places of a dragged cube
        // covered the grid)
        bool drew = false;
        {
            CQ_PROFILE_GPU("Exact Depth");
            const float one = 1.0f;
            glClearBufferfv(GL_DEPTH, 0, &one);
            drew = Renderer3D::RenderGeometryDepth(view, viewProj);
        }
        if (drew && withRange)
            DrawRange(projection, neighbourhoodRadius);
        return drew;
    }
}
