#pragma once

#include "Core/Base/Base.h"

// Dynamic Resolution (Unity / Unreal parity): the Game view and the player draw at a lower internal resolution (temporal upscaling, TAAU, brings it
// back to the output size) while the GPU needs more time per frame than the 60 FPS budget, and return to full resolution when it has room again.
// A fast GPU never leaves 100 %: the scale only moves when the measured GPU time of the whole frame stays over the target (or far under it, to
// climb back). The editor's Scene view is scaled too (only while the GPU is too slow). r.DynamicResolution 0 turns it off; r.DynamicResolutionTarget (ms, 0 = 60 FPS) and
// r.DynamicResolutionMin (0.33 .. 1, default 0.5) tune it.
namespace Conqueror::DynamicResolution
{
    // The GPU work of one application frame is bracketed by these two calls (GL_TIMESTAMP queries; no-ops where unsupported)
    CQ_API void BeginFrame();
    CQ_API void EndFrame();

    // The internal resolution factor now (1 = native); stays 1 while disabled or unmeasured
    CQ_API float Scale();
    inline bool Active() { return Scale() < 0.999f; }
    CQ_API float GpuMs();   // smoothed GPU ms of the frame, 0 before the first result

    CQ_API void SetEnabled(bool on);
    CQ_API bool IsEnabled();
    CQ_API void SetTargetMs(float ms);
    CQ_API float GetTargetMs();
    CQ_API void SetMinScale(float scale);
    CQ_API float GetMinScale();
    // Back to 100 % (a new scene / view)
    CQ_API void Reset();

    // The decision on its own (no GPU): the next scale for a smoothed frame time at a scale. Public for the tests
    CQ_API float NextScale(float scale, float gpuMs, float targetMs, float minScale);
}
