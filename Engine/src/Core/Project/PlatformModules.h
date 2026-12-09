#pragma once

#include "Core/Base/Base.h"

#include <string>
#include <vector>

namespace Conqueror
{
    // Platform support modules (the counterpart of Unity Hub "Modules"): for every target platform, whether the toolchain
    // it needs is on this computer, otherwise what to install. Build Settings, Build All and the hub settings use the
    // same information. No consoles.
    namespace PlatformModules
    {
        enum class Status
        {
            Ready,          // built from this computer with the editor
            Missing,        // the toolchain is missing: the Install text says what to install
            NeedsHost,      // built on another operating system (e.g. a Mac for macOS / iOS)
            CommandLine,    // built from the command line (e.g. QNX SDP), the editor's Build button does not drive it
            NotAvailable    // this engine version has no player for it (iOS, Web)
        };

        struct Module
        {
            std::string Platform;       // TargetPlatform name ("Windows", "Android" ...)
            Status State = Status::Missing;
            std::string Toolchain;      // what is used (e.g. "MinGW-w64 cross compiler")
            std::string Detail;         // the path / version found or the missing part
            std::string Install;        // installation instructions (a command) if missing
        };

        CQ_API const char* StatusName(Status status);
        // All platforms (detected again on every call; fast: PATH and folder checks)
        CQ_API std::vector<Module> Detect();
        CQ_API Module Detect(const std::string& platform);
        // Can it be built from this computer with the editor
        CQ_API bool IsReady(const std::string& platform);
        // Helpers: a program on PATH, the Android SDK root
        CQ_API std::string FindProgram(const std::string& name);
        // The Emscripten SDK folder (emsdk_env.sh): $EMSDK, ~/.cache/emsdk, ~/emsdk; empty if none
        CQ_API std::string FindEmsdk();
        // A prebuilt web player (conqueror.js + .wasm): $CQ_WEB_RUNTIME; empty if none
        CQ_API std::string FindWebRuntime();
        CQ_API std::string AndroidSdkRoot();
    }
}
