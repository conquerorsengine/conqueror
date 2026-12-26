#pragma once

// HarmonyOS (OpenHarmony NDK) platform layer. The app is a HAP: an ArkTS page (the Tools/HarmonyOS template) opens a
// full-window XComponent surface and loads the editor / player .so as a NAPI module. The engine runs on its own thread with
// the desktop's main body; the GLFW functions (GLFWOhos.cpp) provide the XComponent events (surface, mouse, keyboard, touch,
// wheel, frame clock) and the EGL context on the OHNativeWindow. Jobs that need the system UI (document picker, cursor shape,
// opening an address, window title, quitting) go to the ArkTS side as requests (setHostCallback).
#if defined(__OHOS__)

#include "Core/Base/Base.h"

#include <string>
#include <vector>

namespace Conqueror::OHOS
{
    using MainFunction = int (*)(int argc, char** argv);

    // Registers the target's (editor / player) NAPI module; called while the .so is loaded (a static constructor). moduleName is
    // the library name ("ConquerorsEditor" -> libConquerorsEditor.so; ArkTS: import engine from 'libConquerorsEditor.so' and the
    // XComponent libraryname). main is called on the engine thread (the desktop's main body), contentFolder is the folder under
    // filesDir the HAP rawfile contents are extracted into ("editor", "game")
    CQ_API void RegisterModule(const char* moduleName, MainFunction main, const char* contentFolder);

    // The app sandbox folders (ArkTS context.filesDir / cacheDir), they come with setup()
    CQ_API std::string FilesDirectory();
    CQ_API std::string CacheDirectory();
    // The folder the HAP rawfile contents (the cq_files.txt list) are extracted into: the engine resources (editor) or the game
    // files (player)
    CQ_API std::string ContentDirectory();
    // Extra arguments coming with ArkTS start() (e.g. the project folder to open)
    CQ_API const std::vector<std::string>& StartArguments();

    // A request to the ArkTS side (setHostCallback in Index.ets): "cursor", "openUrl", "pick", "title", "quit". false if there is
    // no callback
    CQ_API bool PostHostRequest(const std::string& kind, const std::string& payload);

    // Document picker (ArkTS DocumentViewPicker). Called on the engine thread and waits until the user picks / cancels.
    // extensions: extensions in the ".png" form (empty = all files). The chosen paths into outPaths; false on cancel or
    // error (the error text into error)
    enum class PickerMode
    {
        OpenFile,
        OpenFiles,
        SaveFile,
        PickFolder,
    };
    CQ_API bool ShowPicker(PickerMode mode, const std::vector<std::string>& extensions, const std::string& defaultPath,
                           const std::string& defaultName, std::vector<std::string>& outPaths, std::string& error);

    // Opens the address in the browser / the related app (ArkTS context.openLink)
    CQ_API bool OpenURL(const std::string& url);
}

#endif
