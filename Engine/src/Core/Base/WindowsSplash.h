#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>

// Windows: the loading card of the editor (0.59.3). The card (the project's thumbnail or the emblem, the progress bar, the file being loaded, the project name,
// the logo and the version: the same card as the Linux editor's splash window, LoadingScreen.cpp) is a plain Win32 window drawn with GDI+ in a thread of its own:
// it appears in a fraction of a second when the editor starts (before the graphics device, the scripts and the project load) and keeps moving while the main
// thread is busy. Before this the Windows editor showed an empty white window for up to a minute (the Direct3D 11 backend has no second OpenGL window).
// Everything is a no-op on the other systems.
namespace Conqueror::WindowsSplash
{
#if defined(_WIN32)
    // Opens the card at once (in its thread). projectDir: the project folder (its Library/thumbnail.png is the picture if it exists); the files of
    // Resources/Logo are read from resourceDir (the executable's folder)
    CQ_API void Start(const std::string& projectName, const std::filesystem::path& projectDir, const std::filesystem::path& resourceDir);
    CQ_API void Update(const std::string& step, const std::string& detail, float fraction);
    CQ_API void SetProject(const std::string& projectName);
    CQ_API void Close();     // closes the card (also when it never opened); safe to call more than once
    CQ_API bool IsOpen();
    CQ_API void Cover();     // a dark backdrop over the whole screen behind the card (the window that is about to be shown is still empty for a moment)
#else
    inline void Start(const std::string&, const std::filesystem::path&, const std::filesystem::path&) {}
    inline void Update(const std::string&, const std::string&, float) {}
    inline void SetProject(const std::string&) {}
    inline void Close() {}
    inline bool IsOpen() { return false; }
    inline void Cover() {}
#endif
}
