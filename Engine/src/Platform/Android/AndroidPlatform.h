#pragma once

// Android platform layer: the GLFW subset the engine uses, on top of NativeActivity (android_native_app_glue) + EGL.
// The engine code (window, input, OpenGL context) calls GLFW as on the desktop; this layer carries those calls over to
// Android.
#ifdef __ANDROID__

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

struct android_app;
struct ANativeActivity;

namespace Conqueror::Android
{
    // ANativeActivity_onCreate, after the glue code's own: from then on the app's UI thread takes the input events at once and does not wait for the game
    CQ_API void TakeActivity(ANativeActivity* activity);
    // android_main calls it first
    CQ_API void SetApp(android_app* app);
    CQ_API android_app* GetApp();
    // The app's writable file directory (internalDataPath)
    CQ_API std::string FilesDirectory();
    // Extracts the APK assets/ content (the cq_files.txt list) into the target directory; skipped
    // if the version did not change
    CQ_API bool ExtractAssets(const std::string& destination);
    // Was shutdown requested (APP_CMD_DESTROY)
    CQ_API bool DestroyRequested();
    // If the system UI (Android Automotive car bars) covers part of the surface, the area the game is drawn in, in
    // OpenGL viewport form (bottom-left origin). False if nothing covers it (the whole surface).
    CQ_API bool OutputViewport(int& x, int& y, int& width, int& height);
}

#endif
