#pragma once

#include "Core/Base/Base.h"

#include <cstdint>

// Frames the graphics card did not finish: the system stops work that takes too long (a time limit of the GPU driver), and everything such a frame should have
// drawn is missing or half done. The graphics layer notes it here. What is carried from one frame to the next (temporal anti-aliasing, GI, reflections,
// clouds) starts again, and the pictures that are drawn once and kept (the sky's reflection, the BRDF table) are drawn again
namespace Conqueror::LostFrames
{
    CQ_API void Note();        // any thread
    CQ_API uint32_t Count();   // changes when frames were lost: compare it with the last one seen
}
