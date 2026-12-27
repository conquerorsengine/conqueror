#pragma once

#include <memory>

// Platform detection
#ifdef _WIN32
    #ifdef _WIN64
        #ifndef CQ_PLATFORM_WINDOWS
            #define CQ_PLATFORM_WINDOWS
        #endif
    #else
        #error "x86 Builds are not supported!"
    #endif
#elif defined(__APPLE__)   // not __MACH__: GNU/Hurd defines __MACH__ too, on the GNU Mach kernel
    #include <TargetConditionals.h>
    #if TARGET_OS_IPHONE == 1
        // iOS / iPadOS (device and simulator): Darwin + the POSIX paths shared with macOS (CQ_PLATFORM_MACOS is defined too,
        // like CQ_PLATFORM_LINUX on Android); the window and input are UIKit (Platform/iOS, through the GLFW functions),
        // graphics Metal only. Paths relying on Cocoa and on process functions missing on iOS (system, running tools with fork
        // / exec) are separated with CQ_PLATFORM_IOS
        #define CQ_PLATFORM_IOS
        #define CQ_PLATFORM_MACOS
    #elif TARGET_OS_MAC == 1
        // macOS: POSIX paths + the Vulkan back end (MoltenVK -> Metal); the engine is linked
        // statically
        #define CQ_PLATFORM_MACOS
    #else
        #error "Unknown Apple platform!"
    #endif
#elif defined(__ANDROID__)
    // Android: the Linux kernel + bionic libc. The POSIX paths are shared with Linux; the window, input
    // and EGL context are in the Platform/Android layer (NativeActivity), graphics OpenGL ES 3.x
    #define CQ_PLATFORM_ANDROID
    #define CQ_PLATFORM_LINUX
#elif defined(__OHOS__)
    // HarmonyOS / OpenHarmony (HarmonyOS 5+ PC "2in1" and tablet): the Linux kernel + musl libc, the app is a shared library
    // inside a HAP. The POSIX paths are shared with Linux; the window, input and EGL context are in the Platform/OHOS layer
    // (ArkTS XComponent + OHNativeWindow, a NAPI module), graphics OpenGL ES 3.x. Starting separate processes (hub, tools) and
    // paths specific to the Linux desktop are separated with CQ_PLATFORM_OHOS
    #define CQ_PLATFORM_OHOS
    #define CQ_PLATFORM_LINUX
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
    // BSD (FreeBSD, OpenBSD, NetBSD, DragonFly): POSIX + GLFW (X11 / Wayland), the same paths as Linux. The
    // Linux-specific uses of /proc and sysinfo are guarded separately with CQ_PLATFORM_BSD.
    #define CQ_PLATFORM_BSD
    #define CQ_PLATFORM_LINUX
#elif defined(__QNX__)
    // QNX Neutrino (SDP 7.1 / 8.0, automotive): POSIX. The window, input and EGL context are in the Platform/QNX
    // layer (Screen), graphics OpenGL ES 3.x. The Linux-specific uses of /proc and sysinfo are guarded separately
    // with CQ_PLATFORM_QNX.
    #define CQ_PLATFORM_QNX
    #define CQ_PLATFORM_LINUX
#elif defined(__gnu_hurd__) || defined(__GNU__)
    // GNU/Hurd (Debian GNU/Hurd): glibc + POSIX + GLFW X11 (graphics: Mesa software OpenGL). The Linux paths are shared;
    // the Linux-specific sysinfo and /proc details and the undefined PATH_MAX are guarded separately with CQ_PLATFORM_HURD.
    #define CQ_PLATFORM_HURD
    #define CQ_PLATFORM_LINUX
#elif defined(__EMSCRIPTEN__)
    // Web (WebAssembly, Emscripten): a POSIX-like libc (musl) + an in-memory file system (MEMFS), the window and input
    // through GLFW on the browser canvas, graphics WebGL 2 (OpenGL ES 3.0). The Linux paths are shared; the Linux-specific
    // /proc, sysinfo, dlopen and process functions are guarded separately with CQ_PLATFORM_WEB.
    #define CQ_PLATFORM_WEB
    #define CQ_PLATFORM_LINUX
#elif defined(__linux__)
    #define CQ_PLATFORM_LINUX
#else
    #error "Unknown platform!"
#endif

// DLL support
#ifdef CQ_PLATFORM_WINDOWS
    #if CQ_DYNAMIC_LINK
        #ifdef CQ_BUILD_DLL
            #define CQ_API __declspec(dllexport)
        #else
            #define CQ_API __declspec(dllimport)
        #endif
    #else
        #define CQ_API
    #endif
#elif defined(CQ_PLATFORM_LINUX) || defined(CQ_PLATFORM_MACOS)
    #if CQ_DYNAMIC_LINK
        #ifdef CQ_BUILD_DLL
            #define CQ_API __attribute__((visibility("default")))
        #else
            #define CQ_API
        #endif
    #else
        #define CQ_API
    #endif
#else
    #error Conqueror only supports Windows, Linux and macOS!
#endif

// Debug break
#ifdef CQ_DEBUG_BUILD
    #if defined(CQ_PLATFORM_WINDOWS)
        #define CQ_DEBUGBREAK() __debugbreak()
    #elif defined(CQ_PLATFORM_LINUX) || defined(CQ_PLATFORM_MACOS)
        #include <signal.h>
        #define CQ_DEBUGBREAK() raise(SIGTRAP)
    #else
        #error "Platform doesn't support debugbreak yet!"
    #endif
    #define CQ_ENABLE_ASSERTS
#else
    #define CQ_DEBUGBREAK()
#endif

#define CQ_EXPAND_MACRO(x) x
#define CQ_STRINGIFY_MACRO(x) #x

// Bit operations
#define BIT(x) (1 << x)

// Bind event function
#define CQ_BIND_EVENT_FN(fn) [this](auto&&... args) -> decltype(auto) { return this->fn(std::forward<decltype(args)>(args)...); }

namespace Conqueror
{
    template<typename T>
    using Scope = std::unique_ptr<T>;
    template<typename T, typename ... Args>
    constexpr Scope<T> CreateScope(Args&& ... args)
    {
        return std::make_unique<T>(std::forward<Args>(args)...);
    }

    template<typename T>
    using Ref = std::shared_ptr<T>;
    template<typename T, typename ... Args>
    constexpr Ref<T> CreateRef(Args&& ... args)
    {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }
}

#include "Core/Base/Assert.h"
