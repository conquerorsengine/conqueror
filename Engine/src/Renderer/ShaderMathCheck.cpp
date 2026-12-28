#include "ShaderMathCheck.h"

#include "Renderer/RHI/Shader.h"

#include <glad/glad.h>

#include <cstdint>

namespace Conqueror
{
    std::string CheckShaderMath()
    {
        // Red: isnan, green: isinf, blue: isnan after a calculation, alpha: isnan of a sum (the ways the engine's shaders ask)
        const auto shader = Shader::Create("ShaderMathCheck",
            "#version 450 core\n"
            "void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }\n",
            "#version 450 core\n"
            "layout(location = 0) out vec4 o_Color;\n"
            "uniform int u_Bits;\n"
            "uniform float u_One;\n"
            "uniform float u_Zero;\n"
            "void main()\n"
            "{\n"
            "    float v = intBitsToFloat(u_Bits);\n"
            "    vec3 made = vec3(0.5, v * u_One + u_Zero, 2.0);\n"
            "    o_Color = vec4(isnan(v) ? 1.0 : 0.0, isinf(v) ? 1.0 : 0.0, any(isnan(made)) ? 1.0 : 0.0, isnan(made.x + made.y + made.z) ? 1.0 : 0.0);\n"
            "}\n");
        if (!shader || !shader->IsValid())
            return "the program did not link: " + (shader ? shader->GetLastError() : std::string());

        GLint framebuffer = 0, program = 0, viewport[4] = {}, vertexArray = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray);
        const GLboolean depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE), scissor = glIsEnabled(GL_SCISSOR_TEST);
        for (const GLenum state : { GL_DEPTH_TEST, GL_BLEND, GL_CULL_FACE, GL_SCISSOR_TEST })
            glDisable(state);
        GLuint texture = 0, target = 0, empty = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &texture);
        glTextureStorage2D(texture, 1, GL_RGBA8, 1, 1);
        glCreateFramebuffers(1, &target);
        glNamedFramebufferTexture(target, GL_COLOR_ATTACHMENT0, texture, 0);
        glCreateVertexArrays(1, &empty);
        glBindVertexArray(empty);
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glViewport(0, 0, 1, 1);
        shader->Bind();
        shader->SetFloat("u_One", 1.0f);
        shader->SetFloat("u_Zero", 0.0f);

        struct Number { uint32_t Bits; const char* Name; bool NaN, Infinite; };
        const Number numbers[] = {
            { 0x7FC00000u, "NaN", true, false }, { 0xFFC00000u, "-NaN", true, false }, { 0x7F800000u, "infinity", false, true }, { 0xFF800000u, "-infinity", false, true },
            { 0x3F800000u, "1", false, false }, { 0x00000000u, "0", false, false }, { 0x80000000u, "-0", false, false }, { 0x7F7FFFFFu, "the largest number", false, false },
        };
        std::string wrong;
        for (const Number& n : numbers)
        {
            shader->SetInt("u_Bits", (int)n.Bits);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            uint8_t got[4] = {};
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, got);
            const bool expected[4] = { n.NaN, n.Infinite, n.NaN, n.NaN };
            const char* asked[4] = { "isnan", "isinf", "isnan of a result", "isnan of a sum" };
            for (int i = 0; i < 4; ++i)
                if ((got[i] > 127) != expected[i])
                    wrong += (wrong.empty() ? "" : ", ") + std::string(asked[i]) + " of " + n.Name + (expected[i] ? " says no" : " says yes");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)framebuffer);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram((GLuint)program);
        glBindVertexArray((GLuint)vertexArray);
        if (depth) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
        if (scissor) glEnable(GL_SCISSOR_TEST);
        glDeleteVertexArrays(1, &empty);
        glDeleteFramebuffers(1, &target);
        glDeleteTextures(1, &texture);
        return wrong;
    }
}
