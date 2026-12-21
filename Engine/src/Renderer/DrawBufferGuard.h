#pragma once

// A draw writes only the outputs its fragment shader has. With a draw buffer enabled whose output the shader does not write, the
// value that ends up in that attachment is undefined (OpenGL 4.6, 17.4.1; Direct3D keeps garbage / zero) and radeonsi before Mesa 26.1
// built the pixel shader's export format from all enabled buffers (spi_shader_col_format, fixed in Mesa by 88986dcc9). While this object
// lives, the draw framebuffer that was bound when it was made draws to the outputs in the mask only (bit i = colour attachment i);
// the draw buffers come back when it is destroyed. The debug check CQ_GL_FEEDBACK=1 reports draws that need it ("GL output mismatch").

#include <glad/glad.h>

#include <cstdint>

namespace Conqueror
{
    class DrawBufferGuard
    {
    public:
        explicit DrawBufferGuard(uint32_t writtenMask)
        {
            GLint fb = 0, maxBuffers = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
            if (fb == 0)
                return;
            glGetIntegerv(GL_MAX_DRAW_BUFFERS, &maxBuffers);
            const GLsizei count = maxBuffers < 8 ? (GLsizei)maxBuffers : 8;
            GLenum saved[8] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
            GLenum narrowed[8] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
            bool outside = false;
            for (GLsizei i = 0; i < count; ++i)
            {
                GLint b = GL_NONE;
                glGetIntegerv(GL_DRAW_BUFFER0 + i, &b);
                saved[i] = (GLenum)b;
                if (b == GL_NONE)
                    continue;
                if ((GLenum)b != GL_COLOR_ATTACHMENT0 + (GLenum)i)
                    return;   // another mapping: left alone
                if (writtenMask >> i & 1u)
                    narrowed[i] = (GLenum)b;
                else
                    outside = true;
            }
            if (!outside)
                return;
            for (int i = 0; i < 8; ++i)
                m_Saved[i] = saved[i];
            m_Fb = (GLuint)fb;
            m_Count = count;
            glNamedFramebufferDrawBuffers(m_Fb, count, narrowed);
        }

        ~DrawBufferGuard()
        {
            if (m_Fb)
                glNamedFramebufferDrawBuffers(m_Fb, m_Count, m_Saved);
        }

        DrawBufferGuard(const DrawBufferGuard&) = delete;
        DrawBufferGuard& operator=(const DrawBufferGuard&) = delete;

    private:
        GLuint m_Fb = 0;
        GLsizei m_Count = 0;
        GLenum m_Saved[8] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
    };
}
