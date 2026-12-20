#include "Core/Base/ParentConsole.h"
#include "LauncherApp.h"
#include "LauncherLayer.h"

#include "Core/Base/Base.h"
#include "Core/Application.h"
#include "Core/Logging/Log.h"

#include "Core/Utils/FileSystem.h"

#include <filesystem>
#include <cstdlib>
#include <string>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "Core/Base/NativeDialog.h"
#include "Core/Logging/Log.h"

#include <chrono>
#include <nfd.h>

namespace Conqueror::Launcher
{
    LauncherApp::LauncherApp(const ApplicationSpecification& spec)
        : Application(spec)
    {
        // Window / taskbar icon (X11, Windows; on Wayland the application id + .desktop file)
        GetWindow().SetIcon(FileSystem::ResolveResourcePath("Resources/Logo/AppIcon/conqueror_256.png"));
        // 375: the system file dialog (NFD) was never initialised (it was opened without initialising GTK) and the window's events were
        // not processed while it was open: after "Open Project..." GNOME reported "Not Responding". The dialog now opens while the
        // window's events keep being processed (NativeDialog::Pump)
        {
            const auto t0 = std::chrono::steady_clock::now();
            if (NFD_Init() == NFD_OKAY)
                NFD_SetEventPump(&NativeDialog::Pump, nullptr);
            else
                CQ_CORE_WARN("File dialogs unavailable: {0}", NFD_GetError() ? NFD_GetError() : "NFD_Init failed");
            CQ_CORE_INFO("File dialog backend ready in {0} ms",
                         std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        }
        PushLayer(new LauncherLayer());
    }

    LauncherApp::~LauncherApp()
    {
        NFD_SetEventPump(nullptr, nullptr);
        NFD_Quit();
    }
}

#if defined(_WIN32)
namespace Conqueror::Launcher
{
    // Windows: the editor is started right when the project is chosen, not after the Launcher's window, graphics device and audio are torn down (that
    // took 2-5 s on a slow laptop, the card stayed on screen for that long). Not std::system: it runs "cmd.exe /c <line>", and cmd strips the first
    // and the last quote of a line that starts with a quote and has more than two, and it opens a console window. The Launcher does not wait for it.
    void LaunchEditorNow(const std::string& launchCmd)
    {
        CQ_CORE_INFO("Launching engine: {0}", launchCmd);
        Conqueror::Log::FlushAll();   // the engine may take long to start: have the earlier lines in the file
        // The Launcher's own automation script (tests) must not run again in the editor it starts
        SetEnvironmentVariableW(L"CQ_AUTOMATION", nullptr);
        const int n = MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, nullptr, 0);
        std::wstring line(n > 0 ? (size_t)n : 1, L'\0');
        if (n > 0)
            MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, line.data(), n);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        {
            // The Launcher has the foreground right (the user just clicked in it): the editor may take the foreground when its window appears. Without
            // it Windows can leave the editor window behind another program's window and the closed card looks like an editor that never opened
            AllowSetForegroundWindow(pi.dwProcessId);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            // The Launcher's own shut-down (graphics device, audio, files) runs on in the background at the lowest priority: it must not take the processor
            // from the editor that is starting (two cores on a laptop; the shut-down took seconds)
            SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
        }
        else
            CQ_CORE_ERROR("Could not start the editor (error {0}): {1}", (unsigned)GetLastError(), launchCmd);
    }
}
#endif

Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args)
{
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Launcher";   // 395: window title
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;
    spec.UseAudio = false;   // the Launcher plays no sound; the audio device start-up took 1.7 s of its opening on a slow laptop
    // The window opens when its first frame is drawn (LauncherLayer::OnImGuiRender): until then it was an empty white window on Windows (0.59.3)
    spec.StartHidden = std::getenv("CQ_AUTOMATION") == nullptr || std::getenv("CQ_REAL_START") != nullptr;   // (a test run keeps it visible from the first frame: the hub scripts need the first frames drawn)

    return new Conqueror::Launcher::LauncherApp(spec);
}

int main(int argc, char** argv)
{
    Conqueror::AttachParentConsole();
    // Set the working directory to the executable's folder
    std::filesystem::path exePath = argv[0];
    std::filesystem::path exeDir = exePath.parent_path();
    
    if (!exeDir.empty())
    {
        std::filesystem::current_path(exeDir);
    }

    // Its own log file: the editor the Launcher starts opens Conqueror.log while the Launcher still holds it; on Windows the open file cannot be
    // renamed, so the rotation lost Conqueror.1.log and cut the Launcher's log (the editor's start-up lines were gone from the user's logs)
    Conqueror::LogConfig launcherLog;
    launcherLog.DefaultLogPath = "ConquerorLauncher.log";
    Conqueror::Log::Init(launcherLog);

    CQ_CORE_INFO("Conqueror's Launcher starting...");
    CQ_CORE_INFO("Working Directory: {0}", std::filesystem::current_path().string());

    auto app = Conqueror::CreateApplication({ argc, argv });
    app->Run();
    delete app;

    // Not Windows: the editor is started after the Launcher has shut down (Windows: LaunchEditorNow, called the moment the project is chosen)
    const auto& launchCmd = Conqueror::Launcher::GetPendingLaunchCommand();
    if (!launchCmd.empty())
    {
        CQ_CORE_INFO("Launching engine: {0}", launchCmd);
        Conqueror::Log::FlushAll();
#if !defined(_WIN32)
        unsetenv("CQ_AUTOMATION");   // The Launcher's own automation script (tests) must not run again in the editor it starts
        std::system(launchCmd.c_str());
#endif
    }

    Conqueror::Log::Shutdown();
    return 0;
}
