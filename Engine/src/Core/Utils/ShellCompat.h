#pragma once

#include "Core/Base/Base.h"

#include <cstdio>
#include <cstdlib>

namespace Conqueror
{
    // Shell command: iOS / iPadOS have no shell and no system() (unavailable in the SDK); returns
    // -1 there
#if defined(_WIN32)
    // Windows: cmd.exe /c without a console window (the programs are GUI programs; std::system opened a black window each time); the line is passed
    // as a whole, so a command that starts with a quote and has more quotes works too (ShellCompat.cpp)
    int RunShellHidden(const char* command);
    // _popen without a console window (a GUI program's _popen opens a black cmd.exe window for every call: the script toolchain detection started ~20 of them
    // at every start, 0.59.3): the output of "cmd.exe /d /c <command>" is read from the returned stream, PcloseHidden waits for the program and returns its exit code
    FILE* PopenHidden(const char* command);
    int PcloseHidden(FILE* stream);
    // Is there an executable with this name (or name + PATHEXT) in a PATH folder: a file system search, no program is started
    bool ExistsOnPath(const char* name);
    // Opens a web address (or a file) with its program: ShellExecute, no cmd.exe (system("start url") opened a black window and expanded the % of an address)
    void OpenUrlWindows(const char* url);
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
