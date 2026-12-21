#include "EditorApp.h"
#include "EditorLayer.h"
#include "Core/Debug/StartupTrace.h"
#include "Core/Project/Project.h"
#include "Core/Project/ProjectSerializer.h"

#include "Core/Base/Version.h"
#include "Core/Base/WindowsSplash.h"
#include "Core/Project/EditorInstalls.h"
#include "Core/Utils/FileSystem.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include "Core/Base/NativeDialog.h"
#include "Core/Recording/Recorder.h"
#include "Core/Logging/Log.h"

#include <chrono>
#include <nfd.h>

namespace Conqueror::Editor
{
    EditorApp::EditorApp(const ApplicationSpecification& spec)
        : Application(spec)
    {
        // Window / taskbar icon (X11, Windows; on Wayland the app ID + a .desktop file)
        GetWindow().SetIcon(FileSystem::ResolveResourcePath("Resources/Logo/AppIcon/conqueror_256.png"));
        // The tools in this installation's modules (the bundled JDK, .NET, Zig, Rust ...) onto PATH
        // (47)
        Installs::ApplyModuleToolPaths(std::filesystem::current_path());
        // 375: the system's file dialog (NFD) was never initialised (the dialog was opened without GTK being initialised) and the
        // window's events were not processed while it was open: after "Open Project..." GNOME said "not responding". The dialog now
        // opens while processing the window's events (NativeDialog::Pump)
        {
            const auto t0 = std::chrono::steady_clock::now();
            if (NFD_Init() == NFD_OKAY)
                NFD_SetEventPump(&NativeDialog::Pump, nullptr);
            else
                CQ_CORE_WARN("File dialogs unavailable: {0}", NFD_GetError() ? NFD_GetError() : "NFD_Init failed");
            CQ_CORE_INFO("File dialog backend ready in {0} ms",
                         std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        }
        // 385 / 393: the ffmpeg probe in the background (so the first press of Record / the
        // dropdown does not wait)
        Recorder::StartFFmpegProbe();
        PushLayer(new EditorLayer());
    }

    EditorApp::~EditorApp()
    {
        NFD_SetEventPump(nullptr, nullptr);
        NFD_Quit();
    }
}

Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args)
{
    // --version: writes the version without opening a window (for the Hub's Locate and scripts)
    // (47)
    for (int i = 1; i < args.Count; ++i)
        if (std::strcmp(args.Args[i], "--version") == 0)
        {
            std::printf("Conqueror's Engine %s\n", CQ_ENGINE_VERSION);
            std::fflush(stdout);
            std::exit(0);
        }
    ::Conqueror::StartupTrace::Begin();   // Windows: a synchronous trace of every start-up stage (a hard crash loses the asynchronous log's last lines)
    // Windows: the loading card appears at once (own thread, before the graphics device and the project load; the Direct3D 11 editor has no splash window of the
    // OpenGL kind and showed an empty white window for up to a minute). Not in an automated test run (CQ_AUTOMATION) or with CQ_NO_SPLASH
#if defined(_WIN32)
    if (!std::getenv("CQ_AUTOMATION") && !std::getenv("CQ_NO_SPLASH"))
    {
        std::filesystem::path projectDir;
        std::string projectName = "Conqueror's Engine";
        if (args.Count > 1 && args[1])
        {
            projectDir = args[1];
            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(projectDir, ec))
                if (entry.path().extension() == ".cqproj")
                    projectName = entry.path().stem().string();
        }
        ::Conqueror::WindowsSplash::Start(projectName, projectDir, std::filesystem::current_path());
    }
#endif
    ::Conqueror::StartupTrace::Mark("creating the application / window");
#if defined(_WIN32)
    // Test hook (CQ_TEST_START_CRASH=<marker file>): the first start dies like a driver crash would (the Launcher must start the editor again), the second runs
    if (const char* marker = std::getenv("CQ_TEST_START_CRASH"); marker && *marker)
    {
        std::error_code ec;
        if (!std::filesystem::exists(marker, ec))
        {
            std::ofstream(marker) << "crashed once";
            TerminateProcess(GetCurrentProcess(), 0xC0000005u);
        }
    }
#endif
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Engine";
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";  // Empty - use exe directory
    spec.Width = 1920;
    spec.Height = 1080;
    spec.Maximized = true;   // Fullscreen like the Unity / Unreal editors (except the taskbar); the layout is built with the final size on the first frame (259)
    spec.StartHidden = true;   // while the project loads only the separate splash window shows; the editor is shown on its first frame (270)

    // The project's graphics API setting (Player Settings > Rendering) is read before the window is
    // created
    if (args.Count > 1 && args[1])
    {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(args[1], ec))
        {
            if (entry.path().extension() != ".cqproj")
                continue;
            auto project = std::make_shared<Conqueror::Project>();
            if (Conqueror::ProjectSerializer(project).Deserialize(entry.path()))
                spec.GraphicsBackend = project->GetConfig().Player.GraphicsAPI;
            break;
        }
    }

    return new Conqueror::Editor::EditorApp(spec);
}
