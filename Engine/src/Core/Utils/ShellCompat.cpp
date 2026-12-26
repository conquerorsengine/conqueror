#include <unordered_set>
#include <chrono>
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
    namespace
    {
        // cmd.exe /d /c "<command>". The text is UTF-8, or in the code page of the system when it is not valid UTF-8: std::filesystem::path::string() gives the
        // names of folders in that code page, and read as UTF-8 a letter outside ASCII became '?', so nothing below such a folder was found by the compilers
        std::wstring CommandLine(const char* command)
        {
            UINT page = CP_UTF8;
            DWORD flags = MB_ERR_INVALID_CHARS;
            int n = MultiByteToWideChar(page, flags, command, -1, nullptr, 0);
            if (n <= 0)
            {
                page = CP_ACP;
                flags = 0;
                n = MultiByteToWideChar(page, flags, command, -1, nullptr, 0);
            }
            if (n <= 0)
                return {};
            std::wstring cmd((size_t)n, L'\0');
            MultiByteToWideChar(page, flags, command, -1, cmd.data(), n);
            cmd.resize((size_t)n - 1);
            return L"cmd.exe /d /c \"" + cmd + L"\"";   // cmd removes this outer pair of quotes and runs the rest as written
        }
    }

    int RunShellHidden(const char* command)
    {
        std::wstring line = CommandLine(command);
        if (line.empty())
            return -1;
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
        std::wstring line = CommandLine(command);
        if (line.empty())
            return nullptr;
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

    // The probe of the script languages asks for about ten compilers at every start (and again at every project open): with the PATH folders (~20) and the
    // PATHEXT extensions (~12) that were ~2500 file system calls, 1.2 s on a laptop with a virus scanner (0.59.4). The PATH folders are listed once (a name set,
    // lower case: the Windows file system ignores the case) and the answers come from that; a listing older than 3 seconds is made again (a compiler that was
    // installed while the editor runs is found at the next project open).
    bool ExistsOnPath(const char* name)
    {
        namespace fs = std::filesystem;
        const char* pathEnv = std::getenv("PATH");
        if (!name || !*name || !pathEnv)
            return false;
        auto lower = [](std::string v) {
            for (char& c : v)
                if (c >= 'A' && c <= 'Z')
                    c = (char)(c + 32);
            return v;
        };
        static std::mutex s_Lock;
        static std::unordered_set<std::string> s_Files;   // lower case file names (not folders) of every PATH folder
        static std::string s_ForPath;
        static std::chrono::steady_clock::time_point s_Built;
        std::lock_guard<std::mutex> lock(s_Lock);
        const auto now = std::chrono::steady_clock::now();
        if (s_ForPath != pathEnv || now - s_Built > std::chrono::seconds(3) || s_Built.time_since_epoch().count() == 0)
        {
            s_Files.clear();
            std::string paths = pathEnv;
            std::error_code ec;
            for (size_t i = 0; i < paths.size();)
            {
                size_t j = paths.find(';', i);
                if (j == std::string::npos) j = paths.size();
                std::string dir = paths.substr(i, j - i);
                i = j + 1;
                if (dir.empty()) continue;
                if (dir.front() == '"' && dir.back() == '"' && dir.size() > 1) dir = dir.substr(1, dir.size() - 2);
                for (fs::directory_iterator it(fs::path(dir), fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
                {
                    std::error_code typeEc;   // a reparse point that cannot be examined (an app execution alias) must not stop the listing
                    if (!it->is_directory(typeEc))
                        s_Files.insert(lower(it->path().filename().string()));
                }
                ec.clear();
            }
            s_ForPath = pathEnv;
            s_Built = now;
        }
        std::string pe = std::getenv("PATHEXT") ? std::getenv("PATHEXT") : ".COM;.EXE;.BAT;.CMD";
        const std::string base = lower(name);
        if (s_Files.count(base))
            return true;
        for (size_t i = 0; i < pe.size();)
        {
            size_t j = pe.find(';', i);
            if (j == std::string::npos) j = pe.size();
            if (j > i && s_Files.count(base + lower(pe.substr(i, j - i))))
                return true;
            i = j + 1;
        }
        return false;
    }
}
#endif
