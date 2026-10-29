#pragma once

#include "Core/Base/Base.h"

#include <cstdlib>

namespace Conqueror
{
    // Shell command: iOS / iPadOS have no shell and no system() (unavailable in the SDK); returns
    // -1 there
    inline int RunShell(const char* command)
    {
#if defined(CQ_PLATFORM_IOS)
        (void)command;
        return -1;
#else
        return std::system(command);
#endif
    }
}
