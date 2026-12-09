#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <memory>
#include <string>

#include <glm/glm.hpp>

namespace Conqueror
{
    // Intel XeSS (Upscaling > XeSS, Anti-Aliasing > XeSS AA): Intel's XeSS runtime (libxess.dll, Windows only) is opened at run time;
    // the headers are in External/xess (MIT). The engine draws with OpenGL; XeSS's Vulkan path works through OpenGL <-> Vulkan image
    // sharing (VkGLInterop). The inputs are the same as DLSS / FSR 2's.
    class XeSSUpscaler
    {
    public:
        XeSSUpscaler();
        ~XeSSUpscaler();

        struct Params
        {
            uint32_t Color = 0, Depth = 0, Motion = 0, Output = 0;
            uint32_t RenderWidth = 0, RenderHeight = 0;
            uint32_t DisplayWidth = 0, DisplayHeight = 0;
            glm::vec2 JitterPixels{ 0.0f };
            int Quality = 1;          // UpscaleQualityMode
            bool Native = false;      // XeSS AA
            bool Reset = false;
        };

        bool Dispatch(const Params& params);
        void Destroy();
        bool HasFailed() const;

        // Can this system run XeSS (Windows + libxess.dll + a Vulkan device supporting what XeSS needs); the result is kept
        static bool IsAvailable(std::string& reason);

    private:
        struct State;
        std::unique_ptr<State> m_State;
    };
}
