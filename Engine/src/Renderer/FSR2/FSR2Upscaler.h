#pragma once

#include <cstdint>
#include <memory>

#include <glm/glm.hpp>

namespace Conqueror
{
    // AMD FidelityFX Super Resolution 2 context (OpenGL back end: FSR2GL). Rebuilt when the internal / output size changes.
    // FSR 2 works both as an upscaler (Upscaling > FSR 2) and as anti-aliasing at native resolution (Anti-Aliasing > FSR AA).
    class FSR2Upscaler
    {
    public:
        FSR2Upscaler();
        ~FSR2Upscaler();

        struct Params
        {
            uint32_t Color = 0, ColorFormat = 0;       // colour at the internal resolution (tone-mapped LDR)
            uint32_t Depth = 0, DepthFormat = 0;       // depth at the internal resolution
            uint32_t Motion = 0;                       // RG16F motion vectors (uv, previous - current, unjittered)
            uint32_t Reactive = 0;                     // R8 reactive mask (particles; 0 = none)
            uint32_t Composition = 0;                  // R8 mask of content without motion vectors (the AR camera picture; 0 = none)
            uint32_t Output = 0, OutputFormat = 0;     // a writable texture for the image at the output resolution
            uint32_t RenderWidth = 0, RenderHeight = 0;
            uint32_t DisplayWidth = 0, DisplayHeight = 0;
            glm::vec2 JitterPixels{ 0.0f };            // this frame's jitter (internal resolution pixels)
            float Near = 0.1f, Far = 1000.0f, FovY = 1.0f;
            float FrameTimeMs = 16.6f;
            bool Reset = false;
            bool Sharpen = false;
            float Sharpness = 0.5f;
            float SharpnessEdge = -1.0f;   // Liste 1 item 3: RCAS on geometric edges (negative: the same as Sharpness)
        };

        bool Dispatch(const Params& params);
        void Destroy();
        bool HasFailed() const;
        uint32_t HistoryTexture() const;   // the accumulated image the next Dispatch reads (0: none)

        // The jitter sequence FSR 2 recommends (Halton 2,3; phase count 8 x scale²), internal resolution
        // pixels
        static glm::vec2 JitterOffset(uint32_t frameIndex, uint32_t renderWidth, uint32_t displayWidth);
        static uint32_t JitterPhaseCount(uint32_t renderWidth, uint32_t displayWidth);

    private:
        struct State;
        std::unique_ptr<State> m_State;
    };
}
