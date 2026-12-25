#include "PassSplit.h"

#include "RHI/RendererAPI.h"

#include <glad/glad.h>

#include <string>

namespace Conqueror
{
    namespace
    {
        int s_Mode = -1;
        int s_SharedContexts = 0;

        // The driver does not change while the engine runs
        bool DriverSplitsPasses()
        {
            static const bool s_Radeonsi = RendererAPI::GetDeviceDescription().find("radeonsi") != std::string::npos;
            return s_Radeonsi;
        }
    }

    bool PassSplit::s_Active = false;
    bool PassSplit::s_SameTextures = false;
    int PassSplit::s_Slots = 0;
    std::atomic<int> PassSplit::s_Unsettled{ 0 };

    void PassSplit::SetMode(int mode) { s_Mode = mode < 0 ? -1 : (mode ? 1 : 0); }
    int PassSplit::GetMode() { return s_Mode; }

    void PassSplit::AddSharedContext(int change) { s_SharedContexts += change; }

    void PassSplit::Begin()
    {
        if (s_Unsettled.load(std::memory_order_relaxed) > 0)
            s_Unsettled.fetch_sub(1, std::memory_order_relaxed);
        s_Active = RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && glMemoryBarrier != nullptr
                   && (s_Mode >= 0 ? s_Mode == 1 : DriverSplitsPasses());
        if (!s_Active)
            return;
        // The first batch of the pass starts empty. Polling a fence that was just made closes the batch without submitting the GPU commands; a glFlush
        // here cost 0.08-0.12 ms per frame. With a second context Mesa's glFenceSync waits for the driver thread, then glFlush is the cheaper one
        if (s_SharedContexts > 0)
            glFlush();
        else
        {
            GLsync fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            glClientWaitSync(fence, 0, 0);
            glDeleteSync(fence);
        }
        glMemoryBarrier(GL_FRAMEBUFFER_BARRIER_BIT);
        s_Slots = 0;
        s_SameTextures = false;
    }

    void PassSplit::End() { s_Active = false; }

    void PassSplit::Split(int slots)
    {
        glFlush();
        glMemoryBarrier(GL_FRAMEBUFFER_BARRIER_BIT);
        s_Slots = slots;   // the draw that asked for the split
    }
}
