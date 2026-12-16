#pragma once

#include "Core/Base/Base.h"

#include <cstdlib>

namespace Conqueror
{
    // Shell command: iOS / iPadOS have no shell and no system() (unavailable in the SDK); returns
    // -1 there
#if defined(_WIN32)
    // Windows: cmd.exe /c without a console window (the programs are GUI programs; std::system opened a black window each time); the line is passed
    // as a whole, so a command that starts with a quote and has more quotes works too (ShellCompat.cpp)
    int RunShellHidden(const char* command);
#endif

    inline int RunShell(const char* command)
    {
#if defined(CQ_PLATFORM_IOS)
        (void)command;
        return -1;
#elif defined(_WIN32)
        return RunShellHidden(command);
#else
        return std::system(command);
#endif
    }
}
