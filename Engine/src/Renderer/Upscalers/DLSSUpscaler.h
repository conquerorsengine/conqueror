#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <memory>
#include <string>

#include <glm/glm.hpp>

namespace Conqueror
{
    // NVIDIA DLSS (Upscaling > DLSS, Anti-Aliasing > DLAA): an optional plug-in. NVIDIA's DLSS SDK is not in the repository (the NVIDIA RTX
    // SDKs license does not allow open source distribution): it is built when downloaded with Tools/DLSS/fetch-dlss-sdk.sh and given with
    // -DCQ_DLSS_SDK_DIR=<folder> (CQ_DLSS_ENABLED). The engine draws with OpenGL; DLSS runs on NGX's Vulkan path through OpenGL <-> Vulkan
    // image sharing (VkGLInterop). The inputs are the same as FSR 2's: colour at the internal resolution (tone-mapped), depth, motion vectors;
    // the image at the output resolution.
    class DLSSUpscaler
    {
    public:
        DLSSUpscaler();
        ~DLSSUpscaler();

        struct Params
        {
            uint32_t Color = 0;                     // RGBA8 colour at the internal resolution
            uint32_t Depth = 0;                     // depth at the internal resolution (OpenGL, 0 near / 1 far)
            uint32_t Motion = 0;                    // RG16F motion vectors (uv, previous - current, unjittered)
            uint32_t Output = 0;                    // RGBA8 image at the output resolution
            uint32_t RenderWidth = 0, RenderHeight = 0;
            uint32_t DisplayWidth = 0, DisplayHeight = 0;
            glm::vec2 JitterPixels{ 0.0f };         // this frame's jitter (internal resolution pixels, GL: y up)
            int Quality = 1;                        // UpscaleQualityMode (0 Ultra Quality .. 4 Ultra Performance, 5 Custom)
            bool Native = false;                    // DLAA (anti-aliasing at native resolution)
            bool Reset = false;                     // history invalid (camera cut)
            float FrameTimeMs = 16.6f;
        };

        bool Dispatch(const Params& params);
        void Destroy();
        bool HasFailed() const;

        // Does this build have DLSS (was it built with the SDK)
        static bool IsCompiled();
        // Can this GPU + driver run DLSS: NGX is asked (once, the result is kept). If false, reason is why
        static bool IsAvailable(std::string& reason);

    private:
        struct State;
        std::unique_ptr<State> m_State;
    };
}
