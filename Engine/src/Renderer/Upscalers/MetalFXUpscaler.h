#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <memory>
#include <string>

#include <glm/glm.hpp>

namespace Conqueror
{
    // Apple MetalFX temporal upscaler (Upscaling > MetalFX): only on the Metal back end (macOS 13 / iOS 16 and later, Apple GPU).
    // The Metal counterparts of the GL textures are given to MetalFX (MtlGL); the inputs are the same as DLSS / FSR 2's.
    class MetalFXUpscaler
    {
    public:
        MetalFXUpscaler();
        ~MetalFXUpscaler();

        struct Params
        {
            uint32_t Color = 0, Depth = 0, Motion = 0, Output = 0;
            uint32_t RenderWidth = 0, RenderHeight = 0;
            uint32_t DisplayWidth = 0, DisplayHeight = 0;
            glm::vec2 JitterPixels{ 0.0f };
            bool Reset = false;
        };

        bool Dispatch(const Params& params);
        void Destroy();
        bool HasFailed() const;

        // Metal back end + does this GPU support the MetalFX temporal upscaler
        static bool IsAvailable(std::string& reason);

    private:
        struct State;
        std::unique_ptr<State> m_State;
    };
}
