#include "EditorApp.h"
#include "EditorLayer.h"
#include "Core/Project/Project.h"
#include "Core/Project/ProjectSerializer.h"

#include "Core/Base/Version.h"
#include "Core/Project/EditorInstalls.h"
#include "Core/Utils/FileSystem.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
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
        // Pencere / görev çubuğu simgesi (X11, Windows; Wayland'de uygulama kimliği + .desktop dosyası)
        GetWindow().SetIcon(FileSystem::ResolveResourcePath("Resources/Logo/AppIcon/conqueror_256.png"));
        // Bu kurulumun modüllerindeki araçlar (paketlenmiş JDK, .NET, Zig, Rust ...) PATH'e (47)
        Installs::ApplyModuleToolPaths(std::filesystem::current_path());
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
        // 385 / 393: ffmpeg yoklaması arka planda (Record'a ilk basış / açılır menü beklemesin)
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
    // --version: pencere açmadan sürümü yazar (Hub'ın Locate'i ve betikler için) (47)
    for (int i = 1; i < args.Count; ++i)
        if (std::strcmp(args.Args[i], "--version") == 0)
        {
            std::printf("Conqueror's Engine %s\n", CQ_ENGINE_VERSION);
            std::fflush(stdout);
            std::exit(0);
        }
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Engine";
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";  // Empty - use exe directory
    spec.Width = 1920;
    spec.Height = 1080;
    spec.Maximized = true;   // Unity / Unreal editörü gibi tüm ekran (görev çubuğu hariç); düzen ilk karede son boyutla kurulur (259)
    spec.StartHidden = true;   // proje yüklenirken yalnız ayrı açılış penceresi görünür; editör ilk karesinde gösterilir (270)

    // Projenin grafik API ayarı (Player Settings > Rendering) pencere oluşturulmadan önce okunur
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
