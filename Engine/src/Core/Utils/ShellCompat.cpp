#include "Core/Utils/ShellCompat.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace Conqueror
{
    int RunShellHidden(const char* command)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, command, -1, nullptr, 0);
        if (n <= 0)
            return -1;
        std::wstring line(L"cmd.exe /d /c \"");
        std::wstring cmd((size_t)n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, command, -1, cmd.data(), n);
        cmd.resize((size_t)n - 1);
        line += cmd;
        line += L"\"";   // cmd removes this outer pair of quotes and runs the rest as written
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            return -1;
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return (int)code;
    }
}
#endif
