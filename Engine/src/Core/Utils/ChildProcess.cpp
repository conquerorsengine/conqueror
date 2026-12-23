#include "ChildProcess.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <cwchar>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
// External programs cannot run on mobile / web / sandboxed systems (no posix_spawn below Android API 28, forbidden on
// iOS)
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#define CQ_NO_CHILD_PROCESS 1
#endif

#if defined(CQ_NO_CHILD_PROCESS)
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <spawn.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace Conqueror
{
#if defined(_WIN32) && !defined(CQ_NO_CHILD_PROCESS)
    namespace
    {
        // A single argument by the CommandLineToArgvW rules (spaces / quotes / backslashes)
        std::wstring QuoteArg(const std::wstring& arg)
        {
            if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos)
                return arg;
            std::wstring out = L"\"";
            for (size_t i = 0;; ++i)
            {
                size_t backslashes = 0;
                while (i < arg.size() && arg[i] == L'\\') { ++i; ++backslashes; }
                if (i == arg.size()) { out.append(backslashes * 2, L'\\'); break; }
                if (arg[i] == L'"') { out.append(backslashes * 2 + 1, L'\\'); out += L'"'; }
                else { out.append(backslashes, L'\\'); out += arg[i]; }
            }
            out += L'"';
            return out;
        }

        std::wstring Widen(const std::string& s)
        {
            if (s.empty()) return std::wstring();
            const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
            std::wstring w((size_t)n, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
            return w;
        }

        std::wstring BuildEnvBlock(const std::vector<std::pair<std::string, std::string>>& overrides)
        {
            std::wstring block;
            std::vector<std::pair<std::wstring, std::wstring>> wOverrides;
            wOverrides.reserve(overrides.size());
            for (const auto& [k, v] : overrides)
                wOverrides.emplace_back(Widen(k), Widen(v));
            std::vector<bool> replaced(wOverrides.size(), false);
            if (LPWCH raw = GetEnvironmentStringsW())
            {
                for (const wchar_t* p = raw; *p; p += std::wcslen(p) + 1)
                {
                    std::wstring entry(p);
                    const size_t eq = entry.find(L'=');
                    if (eq != std::wstring::npos && eq > 0)
                    {
                        const std::wstring key = entry.substr(0, eq);
                        for (size_t i = 0; i < wOverrides.size(); ++i)
                        {
                            if (_wcsicmp(key.c_str(), wOverrides[i].first.c_str()) == 0)
                            {
                                entry = wOverrides[i].first + L'=' + wOverrides[i].second;
                                replaced[i] = true;
                                break;
                            }
                        }
                    }
                    block += entry;
                    block.push_back(L'\0');
                }
                FreeEnvironmentStringsW(raw);
            }
            for (size_t i = 0; i < wOverrides.size(); ++i)
            {
                if (!replaced[i])
                {
                    block += wOverrides[i].first + L'=' + wOverrides[i].second;
                    block.push_back(L'\0');
                }
            }
            block.push_back(L'\0');
            return block;
        }
    }
#elif !defined(CQ_NO_CHILD_PROCESS)
    namespace
    {
        std::vector<std::string> BuildPosixEnv(const std::vector<std::pair<std::string, std::string>>& overrides)
        {
            std::vector<std::string> entries;
            std::vector<bool> replaced(overrides.size(), false);
            if (environ)
            {
                for (char** ep = environ; *ep; ++ep)
                {
                    std::string entry(*ep);
                    const size_t eq = entry.find('=');
                    if (eq != std::string::npos && eq > 0)
                    {
                        const std::string key = entry.substr(0, eq);
                        for (size_t i = 0; i < overrides.size(); ++i)
                        {
                            if (key == overrides[i].first)
                            {
                                entry = overrides[i].first + '=' + overrides[i].second;
                                replaced[i] = true;
                                break;
                            }
                        }
                    }
                    entries.push_back(std::move(entry));
                }
            }
            for (size_t i = 0; i < overrides.size(); ++i)
            {
                if (!replaced[i])
                    entries.push_back(overrides[i].first + '=' + overrides[i].second);
            }
            return entries;
        }
    }
#endif

    bool ChildProcess::Run(const std::vector<std::string>& argv, const std::string& stdinData, const std::string& workingDirectory,
                           const std::function<void(const char*, size_t)>& onStdout, int* exitCode)
    {
        return Run(argv, stdinData, workingDirectory, onStdout, Options{}, exitCode);
    }

    bool ChildProcess::Run(const std::vector<std::string>& argv, const std::string& stdinData, const std::string& workingDirectory,
                           const std::function<void(const char*, size_t)>& onStdout, const Options& options, int* exitCode)
    {
        if (exitCode)
            *exitCode = -1;
        if (argv.empty())
            return false;
#if defined(CQ_NO_CHILD_PROCESS)
        (void)stdinData; (void)workingDirectory; (void)onStdout; (void)options;
        return false;
#elif defined(_WIN32)
        SECURITY_ATTRIBUTES sa{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
        HANDLE inRead = nullptr, inWrite = nullptr, outRead = nullptr, outWrite = nullptr;
        if (!CreatePipe(&inRead, &inWrite, &sa, 0))
            return false;
        if (!CreatePipe(&outRead, &outWrite, &sa, 0))
        {
            CloseHandle(inRead); CloseHandle(inWrite);
            return false;
        }
        SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
        HANDLE nul = options.MergeStderr ? nullptr : CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        std::wstring cmd;
        for (size_t i = 0; i < argv.size(); ++i)
        {
            if (i) cmd += L' ';
            cmd += QuoteArg(Widen(argv[i]));
        }
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = inRead;
        si.hStdOutput = outWrite;
        si.hStdError = options.MergeStderr ? outWrite : (nul != INVALID_HANDLE_VALUE ? nul : outWrite);
        PROCESS_INFORMATION pi{};
        const std::wstring wd = Widen(workingDirectory);
        std::wstring envBlock;
        DWORD flags = CREATE_NO_WINDOW;
        if (!options.EnvOverrides.empty())
        {
            envBlock = BuildEnvBlock(options.EnvOverrides);
            flags |= CREATE_UNICODE_ENVIRONMENT;
        }
        const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, flags,
                                       envBlock.empty() ? nullptr : envBlock.data(),
                                       wd.empty() ? nullptr : wd.c_str(), &si, &pi);
        CloseHandle(inRead);
        CloseHandle(outWrite);
        if (nul && nul != INVALID_HANDLE_VALUE)
            CloseHandle(nul);
        if (!ok)
        {
            CloseHandle(inWrite); CloseHandle(outRead);
            return false;
        }
        size_t off = 0;
        while (off < stdinData.size())
        {
            DWORD written = 0;
            if (!WriteFile(inWrite, stdinData.data() + off, (DWORD)std::min<size_t>(stdinData.size() - off, 65536), &written, nullptr) || written == 0)
                break;
            off += written;
        }
        CloseHandle(inWrite);
        char buf[4096];
        DWORD got = 0;
        while (ReadFile(outRead, buf, sizeof(buf), &got, nullptr) && got > 0)
            if (onStdout) onStdout(buf, got);
        CloseHandle(outRead);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        if (exitCode)
            *exitCode = (int)code;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
#else
        int in[2], out[2];
        if (pipe(in) != 0)
            return false;
        if (pipe(out) != 0)
        {
            close(in[0]); close(in[1]);
            return false;
        }
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, in[0], 0);
        posix_spawn_file_actions_adddup2(&fa, out[1], 1);
        if (options.MergeStderr)
            posix_spawn_file_actions_adddup2(&fa, out[1], 2);
        else
            posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addclose(&fa, in[0]);
        posix_spawn_file_actions_addclose(&fa, in[1]);
        posix_spawn_file_actions_addclose(&fa, out[0]);
        posix_spawn_file_actions_addclose(&fa, out[1]);
#if defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 29))
        if (!workingDirectory.empty())
            posix_spawn_file_actions_addchdir_np(&fa, workingDirectory.c_str());
#endif
        std::vector<std::string> args = argv;
        std::vector<char*> cargv;
        for (auto& a : args)
            cargv.push_back(a.data());
        cargv.push_back(nullptr);
        std::vector<std::string> envStrings;
        std::vector<char*> cenv;
        char** envp = environ;
        if (!options.EnvOverrides.empty())
        {
            envStrings = BuildPosixEnv(options.EnvOverrides);
            for (auto& e : envStrings)
                cenv.push_back(e.data());
            cenv.push_back(nullptr);
            envp = cenv.data();
        }
        pid_t pid = 0;
        const int rc = posix_spawnp(&pid, cargv[0], &fa, nullptr, cargv.data(), envp);
        posix_spawn_file_actions_destroy(&fa);
        close(in[0]);
        close(out[1]);
        if (rc != 0)
        {
            close(in[1]); close(out[0]);
            return false;
        }
        // If the process exits early, writing raises SIGPIPE: it is blocked on this thread and the pending signal
        // is consumed afterwards
        sigset_t pipeSet, oldSet;
        sigemptyset(&pipeSet);
        sigaddset(&pipeSet, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &pipeSet, &oldSet);
        size_t off = 0;
        while (off < stdinData.size())
        {
            const ssize_t n = write(in[1], stdinData.data() + off, stdinData.size() - off);
            if (n <= 0)
            {
                if (n < 0 && errno == EINTR)
                    continue;
                break;
            }
            off += (size_t)n;
        }
        close(in[1]);
        // A pending SIGPIPE (sigtimedwait does not exist on macOS / iOS): if it is pending, sigwait
        // returns at once
        sigset_t pending;
        sigemptyset(&pending);
        if (sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE))
        {
            int sig = 0;
            sigwait(&pipeSet, &sig);
        }
        pthread_sigmask(SIG_SETMASK, &oldSet, nullptr);
        char buf[4096];
        while (true)
        {
            const ssize_t n = read(out[0], buf, sizeof(buf));
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                break;
            if (onStdout) onStdout(buf, (size_t)n);
        }
        close(out[0]);
        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        if (exitCode)
            *exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        // If posix_spawnp cannot find the program, the child exits with 127
        return !(WIFEXITED(status) && WEXITSTATUS(status) == 127);
#endif
    }
}
