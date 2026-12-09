#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// Upscaler Self-Test: runs every anti-aliasing method and upscaler selectable on this computer for a few frames and produces a report
// file saying for each whether it worked / gave an error / fell back to another method / is unavailable (with the reason). If someone
// with another GPU (RTX, Intel Arc, RX 7000 ...) sends the report, the methods on that card have really been tried. Start: Debug >
// Rendering > Run Upscaler Self-Test, r.UpscalerSelfTest [file] in the console, --upscaler-self-test[=file] on the command line
namespace Conqueror::UpscalerSelfTest
{
    // Reads the last presented image as RGBA8 (editor: the Game / Viewport view; game: the default framebuffer)
    using ImageReader = std::function<bool(std::vector<uint8_t>& rgba, int& width, int& height)>;
    CQ_API void SetImageReader(ImageReader reader);

    // UpscalerSelfTest.txt in the working folder if report is empty. quitWhenDone: the application closes when
    // done (command line)
    CQ_API bool Start(const std::filesystem::path& report = {}, bool quitWhenDone = false);
    CQ_API void Cancel();
    CQ_API bool IsRunning();
    // Application calls it after every frame's scene drawing (before the UI and the swap)
    CQ_API void OnFrameEnd();

    CQ_API std::string GetStatus();                     // "AA 12 / 33: MSAA" (while running)
    CQ_API const std::string& GetLastReport();          // the text of the last report
    CQ_API const std::filesystem::path& GetLastReportPath();
}
