#pragma once

#include "Core/Base/Base.h"

#include <cstdint>

// A picture or material that is already in use was loaded again because its file changed: surfaces have another colour from one frame to the next, with no motion and no change of the light.
// What is carried from frame to frame (temporal anti-aliasing, GI, reflections) starts again, else the old colour stays in it for a while, longest in thin lines and at edges
namespace Conqueror::ContentChanges
{
    CQ_API void Note();
    CQ_API uint32_t Count();   // compare it with the last one seen
}
