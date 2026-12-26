#include "PassSplit.h"

#include "RHI/RendererAPI.h"

#include <glad/glad.h>

#include <string>
#include <unordered_map>

namespace Conqueror
{
    namespace
    {
        int s_Mode = -1;

        // The driver does not change while the engine runs
        bool DriverSplitsPasses()
        {
            static const bool s_Radeonsi = RendererAPI::GetDeviceDescription().find("radeonsi") != std::string::npos;
            return s_Radeonsi;
        }

        // Ends the batch without submitting anything: Mesa hands a marker of more than 512 characters to the driver at once instead of recording it, and
        // executes the open batch before it (radeonsi only looks whether the text is a number). A glFlush, and as well a fence made and polled, submit the
        // commands to the kernel: 0.3 to 1 ms for each of the 6 to 7 batches of a pass, the main thread waited up to 3 ms for them and the GPU stood idle
        // between the parts (FPS template at 60 FPS, RX 580: the opaque draws 0.80 -> 4.4 ms)
        void EndBatch()
        {
            static const char s_Text[520] = {};
            glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION, GL_DEBUG_TYPE_MARKER, 0, GL_DEBUG_SEVERITY_NOTIFICATION, (GLsizei)sizeof(s_Text), s_Text);
        }

        // The draws after this wait for the pixels of those before it. Of the bits that make radeonsi wait this one costs least (it does not write the
        // colour cache back)
        void WaitForPixels() { glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT); }

        int CountSamplers(uint32_t program)
        {
            GLint uniforms = 0;
            glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &uniforms);
            int samplers = 0;
            for (GLint i = 0; i < uniforms; ++i)
            {
                GLint size = 0;
                GLenum type = 0;
                char name[8];
                glGetActiveUniform(program, (GLuint)i, (GLsizei)sizeof(name), nullptr, &size, &type, name);
                switch (type)
                {
                    // Everything that is no texture in the engine's shaders
                    case GL_FLOAT: case GL_FLOAT_VEC2: case GL_FLOAT_VEC3: case GL_FLOAT_VEC4:
                    case GL_INT: case GL_INT_VEC2: case GL_INT_VEC3: case GL_INT_VEC4:
                    case GL_UNSIGNED_INT: case GL_UNSIGNED_INT_VEC2: case GL_UNSIGNED_INT_VEC3: case GL_UNSIGNED_INT_VEC4:
                    case GL_BOOL: case GL_BOOL_VEC2: case GL_BOOL_VEC3: case GL_BOOL_VEC4:
                    case GL_FLOAT_MAT2: case GL_FLOAT_MAT3: case GL_FLOAT_MAT4:
                        break;
                    default:
                        samplers += size;
                }
            }
            return samplers;
        }
    }

    bool PassSplit::s_Active = false;
    int PassSplit::s_TextureSlots = PassSplit::kTextureSlots;
    const void* PassSplit::s_Geometry = nullptr;
    int PassSplit::s_Slots = 0;
    std::atomic<int> PassSplit::s_Unsettled{ 0 };
    std::atomic<uint32_t> PassSplit::s_Programs{ 0 };

    void PassSplit::SetMode(int mode) { s_Mode = mode < 0 ? -1 : (mode ? 1 : 0); }
    int PassSplit::GetMode() { return s_Mode; }

    void PassSplit::Begin()
    {
        if (s_Unsettled.load(std::memory_order_relaxed) > 0)
            s_Unsettled.fetch_sub(1, std::memory_order_relaxed);
        s_Active = RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && glMemoryBarrier != nullptr && glDebugMessageInsert != nullptr
                   && (s_Mode >= 0 ? s_Mode == 1 : DriverSplitsPasses());
        if (!s_Active)
            return;
        // The first batch of the pass starts empty
        EndBatch();
        WaitForPixels();
        s_Slots = 0;
        s_TextureSlots = kTextureSlots;
        s_Geometry = nullptr;
    }

    void PassSplit::End() { s_Active = false; }

    void PassSplit::MaterialBound(uint32_t program, bool same)
    {
        if (!s_Active || !program)
            return;
        if (same && s_Unsettled.load(std::memory_order_relaxed) == 0)
        {
            s_TextureSlots = 0;
            return;
        }
        static std::unordered_map<uint32_t, int> s_Samplers;
        static uint32_t s_Seen = 0;
        const uint32_t programs = s_Programs.load(std::memory_order_relaxed);
        if (s_Seen != programs)   // a program was linked: it may have the number of a deleted one
        {
            s_Samplers.clear();
            s_Seen = programs;
        }
        auto it = s_Samplers.find(program);
        if (it == s_Samplers.end())
            it = s_Samplers.emplace(program, CountSamplers(program)).first;
        s_TextureSlots = kProgramSlots + 2 * it->second;
    }

    void PassSplit::Split(int slots)
    {
        EndBatch();
        WaitForPixels();
        s_Slots = slots;   // the draw that asked for the split
    }
}
