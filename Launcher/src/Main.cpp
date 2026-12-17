#include "Core/Base/ParentConsole.h"
#include "LauncherApp.h"
#include "LauncherLayer.h"

#include "Core/Base/Base.h"
#include "Core/Application.h"
#include "Core/Base/WindowsSplash.h"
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

Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args)
{
    // Windows: the loading card (own thread) is on screen at once while the window, the graphics device and the Hub load; closed when the Launcher's window is
    // shown (LauncherLayer::OnUpdate). Not in a test run.
#if defined(_WIN32)
    if ((!std::getenv("CQ_AUTOMATION") || std::getenv("CQ_REAL_START")) && !std::getenv("CQ_NO_SPLASH"))
    {
        ::Conqueror::WindowsSplash::Start("Conqueror's Launcher", std::filesystem::path(), std::filesystem::current_path());
        ::Conqueror::WindowsSplash::Update("Starting the Launcher", "", 0.4f);
    }
#endif
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Launcher";   // 395: window title
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;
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

    Conqueror::Log::Init();

    CQ_CORE_INFO("Conqueror's Launcher starting...");
    CQ_CORE_INFO("Working Directory: {0}", std::filesystem::current_path().string());

    auto app = Conqueror::CreateApplication({ argc, argv });
    app->Run();
    delete app;

    const auto& launchCmd = Conqueror::Launcher::GetPendingLaunchCommand();
    if (!launchCmd.empty())
    {
        CQ_CORE_INFO("Launching engine: {0}", launchCmd);
        Conqueror::Log::FlushAll();   // the engine may take long to start: have the earlier lines in the file
        // The Launcher's own automation script (tests) must not run again in the editor it starts
#if defined(_WIN32)
        SetEnvironmentVariableW(L"CQ_AUTOMATION", nullptr);
#else
        unsetenv("CQ_AUTOMATION");
#endif
#if defined(_WIN32)
        // Not std::system: it runs "cmd.exe /c <line>", and cmd strips the first and the last quote of a line that starts with a quote and has more
        // than two ("exe" "project" became exe" "project: "not recognized"), so the editor never started from the Launcher (0.59.0) and cmd opened a
        // console window next to the GUI programs. The editor is started directly and the Launcher does not wait for it.
        {
            const int n = MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, nullptr, 0);
            std::wstring line(n > 0 ? (size_t)n : 1, L'\0');
            if (n > 0)
                MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, line.data(), n);
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
            {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
            else
                CQ_CORE_ERROR("Could not start the editor (error {0}): {1}", (unsigned)GetLastError(), launchCmd);
        }
#else
        std::system(launchCmd.c_str());
#endif
    }

    Conqueror::Log::Shutdown();
    return 0;
}
