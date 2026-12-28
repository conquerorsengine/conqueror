#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    // Do isnan() and isinf() of a shader answer right with this graphics API and its compiler? The post effects keep a broken pixel out of their histories
    // with them (one NaN would spread over the picture and stay). A compiler that may assume "there are no such numbers" (Metal's default, FXC without
    // its strict mode) can turn the question into "no". Draws one pixel per number and reads it back. Empty: right, else what was wrong
    CQ_API std::string CheckShaderMath();
}
