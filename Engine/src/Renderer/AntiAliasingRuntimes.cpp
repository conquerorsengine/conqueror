// Are the vendor upscalers' runtime libraries on this computer (AntiAliasing::Caps): the card and the driver themselves are asked,
// not a fixed list. windows.h is in a separate file (so it does not mix with the GL headers and the min / max macros).
#include "Core/Base/Base.h"

#include <filesystem>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#endif

namespace Conqueror::AntiAliasing::Detail
{
    // NVIDIA NGX: the runtime that loads DLSS is installed with the NVIDIA driver. Windows: the driver writes its path to
    // HKLM\SOFTWARE\NVIDIA Corporation\Global\NGXCore\FullPath; Linux: libnvidia-ngx.so.1 (driver 470 and later)
    bool FindNGXRuntime()
    {
#if defined(_WIN32)
        char path[1024] = {};
        DWORD size = sizeof(path);
        return RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\NVIDIA Corporation\\Global\\NGXCore", "FullPath", RRF_RT_REG_SZ, nullptr, path, &size) ==
               ERROR_SUCCESS;
#elif defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
        const char* dirs[] = { "/usr/lib/x86_64-linux-gnu", "/usr/lib/aarch64-linux-gnu", "/usr/lib64", "/usr/lib", "/usr/lib/nvidia",
                               "/usr/lib64/nvidia", "/run/opengl-driver/lib" };
        std::error_code ec;
        for (const char* d : dirs)
            if (std::filesystem::exists(std::filesystem::path(d) / "libnvidia-ngx.so.1", ec))
                return true;
        return false;
#else
        return false;
#endif
    }

    // Intel XeSS: libxess.dll shipped with the game (Windows only): in the game folder or on the DLL search path
    bool FindXeSSRuntime()
    {
#if defined(_WIN32)
        char found[MAX_PATH] = {};
        return SearchPathA(nullptr, "libxess.dll", nullptr, MAX_PATH, found, nullptr) > 0;
#else
        return false;
#endif
    }
}
