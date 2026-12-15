#include "Core/Base/ParentConsole.h"
#include "LauncherApp.h"
#include "LauncherLayer.h"

#include "Core/Base/Base.h"
#include "Core/Application.h"
#include "Core/Logging/Log.h"

#include "Core/Utils/FileSystem.h"

#include <filesystem>
#include <cstdlib>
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
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Launcher";   // 395: window title
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;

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
        std::system(launchCmd.c_str());
    }

    Conqueror::Log::Shutdown();
    return 0;
}
