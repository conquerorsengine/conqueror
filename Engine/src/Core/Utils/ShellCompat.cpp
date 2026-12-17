#include "Core/Utils/ShellCompat.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <fcntl.h>
#include <io.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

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

    namespace
    {
        std::mutex& PopenMutex() { static auto* m = new std::mutex(); return *m; }
        std::map<FILE*, HANDLE>& PopenProcesses() { static auto* m = new std::map<FILE*, HANDLE>(); return *m; }
    }

    FILE* PopenHidden(const char* command)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, command, -1, nullptr, 0);
        if (n <= 0)
            return nullptr;
        std::wstring line(L"cmd.exe /d /c \"");
        std::wstring cmd((size_t)n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, command, -1, cmd.data(), n);
        cmd.resize((size_t)n - 1);
        line += cmd;
        line += L"\"";
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        HANDLE readEnd = nullptr, writeEnd = nullptr;
        if (!CreatePipe(&readEnd, &writeEnd, &sa, 0))
            return nullptr;
        SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);   // the child must not inherit the read end
        HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = nul != INVALID_HANDLE_VALUE ? nul : nullptr;
        si.hStdOutput = writeEnd;
        si.hStdError = writeEnd;
        PROCESS_INFORMATION pi{};
        const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(writeEnd);
        if (nul != INVALID_HANDLE_VALUE)
            CloseHandle(nul);
        if (!ok)
        {
            CloseHandle(readEnd);
            return nullptr;
        }
        CloseHandle(pi.hThread);
        const int fd = _open_osfhandle((intptr_t)readEnd, _O_RDONLY | _O_BINARY);
        FILE* stream = fd >= 0 ? _fdopen(fd, "r") : nullptr;
        if (!stream)
        {
            if (fd >= 0) _close(fd); else CloseHandle(readEnd);
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hProcess);
            return nullptr;
        }
        std::lock_guard<std::mutex> lock(PopenMutex());
        PopenProcesses()[stream] = pi.hProcess;
        return stream;
    }

    int PcloseHidden(FILE* stream)
    {
        if (!stream)
            return -1;
        HANDLE process = nullptr;
        {
            std::lock_guard<std::mutex> lock(PopenMutex());
            auto it = PopenProcesses().find(stream);
            if (it != PopenProcesses().end())
            {
                process = it->second;
                PopenProcesses().erase(it);
            }
        }
        fclose(stream);
        if (!process)
            return -1;
        WaitForSingleObject(process, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
        return (int)code;
    }

    void OpenUrlWindows(const char* url)
    {
        ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
    }

    bool ExistsOnPath(const char* name)
    {
        namespace fs = std::filesystem;
        const char* pathEnv = std::getenv("PATH");
        if (!name || !*name || !pathEnv)
            return false;
        std::vector<std::string> exts;
        std::string pe = std::getenv("PATHEXT") ? std::getenv("PATHEXT") : ".COM;.EXE;.BAT;.CMD";
        for (size_t i = 0; i < pe.size();)
        {
            size_t j = pe.find(';', i);
            if (j == std::string::npos) j = pe.size();
            if (j > i) exts.push_back(pe.substr(i, j - i));
            i = j + 1;
        }
        std::string paths = pathEnv;
        std::error_code ec;
        for (size_t i = 0; i < paths.size();)
        {
            size_t j = paths.find(';', i);
            if (j == std::string::npos) j = paths.size();
            std::string dir = paths.substr(i, j - i);
            i = j + 1;
            if (dir.empty()) continue;
            if (!dir.empty() && dir.front() == '"' && dir.back() == '"' && dir.size() > 1) dir = dir.substr(1, dir.size() - 2);
            const fs::path base(dir);
            if (fs::exists(base / name, ec) && !fs::is_directory(base / name, ec))
                return true;
            for (const std::string& e : exts)
                if (fs::exists(base / (std::string(name) + e), ec))
                    return true;
        }
        return false;
    }
}
#endif
