#pragma once

#include "Core/Base/Base.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <string>

namespace Conqueror
{
    // The scene's depth is stored the other way round: 1 at the near plane, 0 at the far one, in 32-bit floating point. The numbers of a float lie closest
    // together near 0, the depths of a perspective closest together far away: both ends meet, and two surfaces a few micrometres apart are told apart at 30 m.
    // With the usual 24-bit depth and a near plane of 3 cm one step was 1.8 mm at 30 m and 7 mm at 60 m: the paper 1.5 mm in front of a target's board flickered.
    //
    // Being reversed is a property of a framebuffer (Mark). While a marked one is the draw target the clip space goes from 0 to 1, the depth test, the
    // clear value and the polygon offset are turned round; everybody goes on asking for GL_LESS, clears to 1 and pulls forward with a negative offset. Shadow
    // maps, probes and every other target stay as they are.
    // The programs are changed when they are compiled (Patch). A vertex program that multiplies with a view-projection matrix writes its depth from the
    // distance w alone: no difference of two large numbers. Every other one (the sky, a full-screen picture, a matrix of its own) has the depth it computed turned
    // round. In a fragment program gl_FragCoord.z and gl_FragDepth keep their usual meaning, in the scripts' and materials' shaders too.
    // Programs that read a depth texture take it through CQ_SCENE_DEPTH (Include/SceneDepth.glsl): 1 - the stored value, the depth all of them know.
    class CQ_API SceneDepth
    {
    public:
        // After the GL functions are loaded, before the first shader. Without clip control (some OpenGL ES devices) nothing is reversed
        static void Install();
        static void Shutdown();
        static bool Reversed();

        static void Mark(uint32_t framebuffer);
        static void Unmark(uint32_t framebuffer);
        static bool IsMarked(uint32_t framebuffer);
        // GL_DEPTH32F_STENCIL8 if the depth is reversed, else GL_DEPTH24_STENCIL8
        static uint32_t Format();

        // The matrix the next draws into a marked target use
        static void SetProjection(const glm::mat4& projection);
        // While it lives, the draws use this view-projection (sprites, text, icons): the camera's own depth if it is the same projection, else the depth the matrix
        // gives, turned round
        class CQ_API Matrix
        {
        public:
            explicit Matrix(const glm::mat4& viewProjection);
            ~Matrix();
            Matrix(const Matrix&) = delete;
            Matrix& operator=(const Matrix&) = delete;

        private:
            glm::vec4 m_Before;
        };

        // The source of a program's stage (glShaderSource's type) as it is compiled
        static std::string Patch(uint32_t stage, const std::string& source);
        // Every direct read of a depth sampler (texture, texelFetch, ...) in a program somebody else wrote gives the usual depth. False: the sampler is also used
        // another way (handed to a function), the program needs a texture that holds the usual depth
        static bool WrapReads(std::string& source, const std::string& sampler);
        // The usual depth (0 near, 1 far) of a stored one read back by the CPU
        static float FromStored(float stored) { return Reversed() ? 1.0f - stored : stored; }
        // The same for a value read with glReadPixels from whatever is bound
        static float FromBoundTarget(float stored);
    };
}
