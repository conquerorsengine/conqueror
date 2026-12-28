#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Conqueror
{
    // Script-driven UI automation used for automated editor tests, demo
    // recordings and CI screenshots.
    //
    // Activated with the CQ_AUTOMATION environment variable or the
    // --automation=<script> command line flag. A script is a text file with one
    // command per line ('#' starts a comment, quotes group arguments):
    //
    //   wait 30                       # wait N frames
    //   click_item "Lighting"         # click a widget by its label
    //   click_item "Bake" "Lighting"  # ...restricted to a window
    //   click_item_offset "Bake" 200 0 "Lighting"  # click 200 px to the right of a widget
    //   key ctrl+s                    # keyboard shortcut
    //   screenshot out/lighting.png   # main window capture (PNG)
    //   quit
    //
    // Layers can register their own commands (e.g. the editor's "select",
    // "play", "window") with RegisterCommand().
    class CQ_API Automation
    {
    public:
        using CommandArgs = std::vector<std::string>;
        // Return false and fill 'error' to report a failed command.
        using CommandHandler = std::function<bool(const CommandArgs& args, std::string& error)>;

        // Reads CQ_AUTOMATION / --automation=. Safe to call when inactive.
        static void Init(int argc, char** argv);
        static void Shutdown();

        static bool IsActive();
        static bool WantsQuit();

        static void RegisterCommand(const std::string& name, CommandHandler handler);
        static void UnregisterCommand(const std::string& name);
        // Runs the registered (editor) commands directly (the Console panel's "/" commands)
        static bool ExecuteCommandLine(const std::string& line, std::string& error);
        static std::vector<std::string> GetCommandNames();

        // Frame hooks (called by Application / ImGuiLayer)
        static void OnFrameBegin();
        static void BeforeImGuiNewFrame();
        static void InjectImGuiInput();
        static void OnFrameRendered(uint32_t framebufferWidth, uint32_t framebufferHeight);

        // Writes the current back buffer of the bound default framebuffer.
        static bool CaptureBackbuffer(const std::string& path, uint32_t width, uint32_t height);

        // Used by commands that need the script to pause for N frames.
        static void WaitFrames(int frames);
        // Mouse input in absolute ImGui screen coordinates (e.g. painting cells in the viewport).
        static void QueueMouseMove(float x, float y);
        static void QueueMouseClick(float x, float y, int button = 0);
        static void QueueMouseDrag(float x0, float y0, float x1, float y1, int steps = 12, int button = 0);
        static void Report(const std::string& line);
        // CQ_AUTOMATION_SLOWER=<factor> (at least 1): the time limits of a script ("timeout", "wait_until", "frame_time expect_...") times this, for a machine without a graphics card
        static double SlowMachine();

        // A check that runs over the next N frames on the image shown on screen (the window's back buffer, before the swap). false +
        // error: FAIL; OK when N frames pass. (Everything ImGui draws over the panel image counts: a dark area, a stretched frame
        // ...)
        using FrameCheck = std::function<bool(uint32_t framebufferWidth, uint32_t framebufferHeight, std::string& error)>;
        static void AddFrameCheck(const std::string& label, int frames, FrameCheck check);
        // RGBA region from the back buffer (bottom-left origin, pixels)
        static bool ReadBackbufferRegion(int x, int y, int w, int h, std::vector<uint8_t>& rgba);
    };
}
