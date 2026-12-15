#pragma once

// Windows: the editor, the Launcher and the player are GUI programs (no black console window when they are opened from the Start menu or a double click, 0.59.0 opened
// one). When one is started from a terminal the log lines still go to that terminal: the parent's console is attached
#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <cstdio>

namespace Conqueror
{
    inline void AttachParentConsole()
    {
        if (AttachConsole(ATTACH_PARENT_PROCESS))
        {
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
            freopen_s(&f, "CONOUT$", "w", stderr);
            freopen_s(&f, "CONIN$", "r", stdin);
        }
    }
}
#else
namespace Conqueror
{
    inline void AttachParentConsole() {}
}
#endif
