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
        // Pencere / görev çubuğu simgesi (X11, Windows; Wayland'de uygulama kimliği + .desktop dosyası)
        GetWindow().SetIcon(FileSystem::ResolveResourcePath("Resources/Logo/AppIcon/conqueror_256.png"));
        // 375: sistemin dosya iletişim kutusu (NFD) hiç başlatılmıyordu (GTK başlatılmadan kutu açılmaya çalışılıyordu) ve kutu açıkken
        // pencerenin olayları işlenmiyordu: "Open Project..." sonrası GNOME "Yanıtlamıyor" diyordu. Kutu artık pencerenin olaylarını
        // işleyerek açılır (NativeDialog::Pump)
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
    spec.Name = "Conqueror's Launcher";   // 395: pencere başlığı
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;

    return new Conqueror::Launcher::LauncherApp(spec);
}

int main(int argc, char** argv)
{
    // Working directory'yi executable'ın bulunduğu yere ayarla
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
        Conqueror::Log::FlushAll();   // motor açılıp uzun sürebilir: önceki satırlar dosyada olsun
        std::system(launchCmd.c_str());
    }

    Conqueror::Log::Shutdown();
    return 0;
}
