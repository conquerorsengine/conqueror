#pragma once

// iOS / iPadOS player: the UIKit application (Runtime/src/iOSMain.mm) sets the engine up in application:didFinishLaunching; the
// window and input with the GLFW functions in GLFWiOS.mm (UIWindow + a view with a CAMetalLayer), frames with CADisplayLink on
// the display refresh.
#include <string>

namespace Conqueror
{
    class Application;
}

namespace Conqueror::iOS
{
    // The game files are in the app bundle (<App>.app/game, read-only); since the engine writes caches into the project folder,
    // they are copied to Library/Application Support/game on first launch (or when the bundle version changes). Returns the
    // copied folder (an error if empty)
    std::string PrepareGameFolder();
    // Writable folders (the app sandbox)
    std::string LibraryDirectory();
    std::string CachesDirectory();

    // Main loop: Application::RunFrame on the display refresh (the UIKit main thread); pauses when the app goes to the
    // background (iOS does not allow GPU work in the background). The process ends when the game closes
    void RunFrameLoop(Application* app);

    // The game view's CAMetalLayer (the Metal back end draws)
    void* MetalLayer();
    // Pixels per point (Retina: 2 / 3)
    float ContentScale();
    // Opens the address in Safari / the related app (http, https, mailto ...)
    void OpenURL(const std::string& url);
}
