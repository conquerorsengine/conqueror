#pragma once

// The executable path of the running process (POSIX): the /proc/self/exe link on Linux / Android, the
// /proc/self/exefile text file on QNX, _NSGetExecutablePath on macOS, sysctl (KERN_PROC_PATHNAME) on FreeBSD / NetBSD
// / DragonFly. OpenBSD does not give the path (returns empty, the caller falls back to the working folder). Windows
// uses GetModuleFileName.
#if !defined(_WIN32)

#include <unistd.h>
#if defined(__APPLE__)
    #include <mach-o/dyld.h>
#elif defined(__FreeBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
    #include <sys/types.h>
    #include <sys/sysctl.h>
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace Conqueror
{
    inline std::string SelfExecutablePath()
    {
        char buffer[4096];
#if defined(__APPLE__)
        uint32_t size = sizeof(buffer);
        return _NSGetExecutablePath(buffer, &size) == 0 ? std::string(buffer) : std::string();
#elif defined(__FreeBSD__) || defined(__DragonFly__)
        int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
        size_t size = sizeof(buffer);
        return sysctl(mib, 4, buffer, &size, nullptr, 0) == 0 && size > 1 ? std::string(buffer) : std::string();
#elif defined(__NetBSD__)
        int mib[4] = { CTL_KERN, KERN_PROC_ARGS, -1, KERN_PROC_PATHNAME };
        size_t size = sizeof(buffer);
        return sysctl(mib, 4, buffer, &size, nullptr, 0) == 0 && size > 1 ? std::string(buffer) : std::string();
#elif defined(__OpenBSD__)
        (void)buffer;
        return {};
#elif defined(__OHOS__)
        // HarmonyOS: the process is the system's app launcher (appspawn), /proc/self/exe points to it. The engine's
        // "executable folder" is the folder the HAP contents are extracted to (the Platform/OHOS module reports it with
        // CQ_OHOS_EXECUTABLE)
        (void)buffer;
        const char* exe = std::getenv("CQ_OHOS_EXECUTABLE");
        return exe && *exe ? std::string(exe) : std::string();
#elif defined(__QNX__)
        std::FILE* f = std::fopen("/proc/self/exefile", "r");
        if (!f)
            return {};
        const size_t n = std::fread(buffer, 1, sizeof(buffer) - 1, f);
        std::fclose(f);
        std::string path(buffer, n);
        while (!path.empty() && (path.back() == '\0' || path.back() == '\n'))
            path.pop_back();
        return path;
#else
        const ssize_t n = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        return n > 0 ? std::string(buffer, (size_t)n) : std::string();
#endif
    }
}

#endif
