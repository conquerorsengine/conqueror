#include "Core/Base/ParentConsole.h"
#include "Core/Application.h"
#include "Core/Project/Project.h"
#include "Core/Utils/Platform.h"
#include "Core/Project/ProjectSerializer.h"
#include "Core/Project/GamePackage.h"
#include "Core/Utils/DynamicLibrary.h"
#include "RuntimeLayer.h"
#include "Scripting/ScriptRuntime.h"
#include <chrono>
#include <cstdio>
#include <thread>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace Conqueror::Runtime
{
    class RuntimeApp : public Application
    {
    public:
        RuntimeApp(const ApplicationSpecification& spec, const std::filesystem::path& projectPath, const std::filesystem::path& packagePath = {})
            : Application(spec)
        {
            PushLayer(new RuntimeLayer(projectPath, packagePath));
        }

        ~RuntimeApp()
        {
        }
    };

    namespace
    {
        // Project folder: the first argument that does not start with "--"; otherwise the game's own folder (on a double-click
        // the working directory may be the home folder), and failing that the working directory
        std::filesystem::path FindProjectPath(const ApplicationCommandLineArgs& args)
        {
            for (int i = 1; i < args.Count; ++i)
            {
                std::string a = args.Args[i] ? args.Args[i] : "";
                if (a.rfind("--", 0) == 0)
                {
                    // Options that take a value
                    if ((a == "--connect" || a == "--port") && i + 1 < args.Count)
                        ++i;
                    continue;
                }
                return a;
            }
            std::error_code ec;
            const auto exeDir = DynamicLibrary::ExecutableDirectory();
            for (const auto& entry : std::filesystem::directory_iterator(exeDir, ec))
                if (entry.path().extension() == ".cqproj")
                    return exeDir;
            const auto cwd = std::filesystem::current_path(ec);
            for (const auto& entry : std::filesystem::directory_iterator(cwd, ec))
                if (entry.path().extension() == ".cqproj")
                    return cwd;
            return {};   // no game: the player's start screen ("Open a .cqspace" + recently opened)
        }
    }
}

Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args)
{
    ApplicationSpecification spec;
    spec.Name = "Conqueror Game";
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;

    std::filesystem::path projectPath = Conqueror::Runtime::FindProjectPath(args);
    // Portable game package (264): conquerorsruntime <game>.cqspace, or a double-click through the file association
    std::filesystem::path packagePath;
    std::error_code ec;
    if (Conqueror::GamePackage::IsPackagePath(projectPath.string()) && std::filesystem::is_regular_file(projectPath, ec))
    {
        packagePath = std::filesystem::absolute(projectPath, ec);
        projectPath.clear();
    }

    // Window title and size from the project settings (Player Settings): the .cqproj in the game's folder or inside the package
    for (int once = 0; once < 1; ++once)
    {
        auto project = std::make_shared<Project>();
        bool loaded = false;
        if (!packagePath.empty())
        {
            Conqueror::GamePackage::Manifest manifest;
            std::string text;
            if (Conqueror::GamePackage::ReadManifest(packagePath.string(), manifest) &&
                Conqueror::GamePackage::ReadFile(packagePath.string(), manifest.ProjectFile, text))
                loaded = ProjectSerializer(project).DeserializeText(text, packagePath.parent_path() / manifest.ProjectFile);
        }
        else if (!projectPath.empty())
        {
            for (const auto& entry : std::filesystem::directory_iterator(projectPath, ec))
                if (entry.path().extension() == ".cqproj")
                {
                    loaded = ProjectSerializer(project).Deserialize(entry.path());
                    break;
                }
        }
        if (loaded)
        {
            const auto& cfg = project->GetConfig();
            if (!cfg.Name.empty())
                spec.Name = cfg.Name;
            // Development Build: Script Debugging (scripts without optimisation) and Wait For Debugger (wait until one attaches)
            if (cfg.Build.DevelopmentBuild && cfg.Build.ScriptDebugging)
                Conqueror::Scripting::ScriptDebugMode() = true;
            if (cfg.Build.DevelopmentBuild && cfg.Build.WaitForDebugger && !Conqueror::Platform::IsDebuggerAttached())
            {
                std::fprintf(stderr, "Waiting for a debugger to attach (process id %u)...\n", (unsigned)Conqueror::Platform::GetProcessID());
                while (!Conqueror::Platform::IsDebuggerAttached())
                    std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            spec.Width = (uint32_t)cfg.Player.Width;
            spec.Height = (uint32_t)cfg.Player.Height;
            spec.GraphicsBackend = cfg.Player.GraphicsAPI;
#if !defined(_WIN32)
            // Window application id (Wayland app_id / X11 class): the product name (lower case); the desktop icon matches it
            if (!std::getenv("CQ_APP_ID") && !cfg.Name.empty())
            {
                std::string id;
                for (char c : cfg.Name)
                    if (std::isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.')
                        id += (char)std::tolower((unsigned char)c);
                if (!id.empty())
                    setenv("CQ_APP_ID", id.c_str(), 0);
            }
#endif
            // Platform settings (Project Settings > Player > Platform Settings); the user's environment variable takes priority
#if defined(CQ_PLATFORM_QNX)
            if (!cfg.Player.QNX.FillDisplay)
                setenv("CQ_QNX_WINDOWED", "1", 0);
            if (!cfg.Player.QNX.ScreenAppID.empty())
                setenv("CQ_APP_ID", cfg.Player.QNX.ScreenAppID.c_str(), 0);
#elif defined(CQ_PLATFORM_LINUX) && !defined(CQ_PLATFORM_ANDROID)
    #if defined(CQ_PLATFORM_BSD)
            const int displayServer = cfg.Player.BSD.DisplayServer;
    #else
            const int displayServer = cfg.Player.Linux.DisplayServer;
    #endif
            if (displayServer == 1 || displayServer == 2)
                setenv("CQ_DISPLAY_SERVER", displayServer == 1 ? "wayland" : "x11", 0);
#endif
        }
        break;
    }
    // Steam Deck: the screen's own resolution (1280x800, 16:10)
    if (Conqueror::Platform::IsSteamDeck())
    {
        spec.Width = 1280;
        spec.Height = 800;
    }

    return new Conqueror::Runtime::RuntimeApp(spec, projectPath, packagePath);
}

// Shared body of the desktop main() and the Android android_main() (AndroidMain.cpp)
int CQ_RuntimeMain(int argc, char** argv)
{
    Conqueror::Log::Init();
    CQ_CORE_INFO("Starting Conqueror Runtime...");

    auto app = Conqueror::CreateApplication({ argc, argv });
    app->Run();
    delete app;
    Conqueror::Log::Shutdown();   // the last log lines into the file as well

    return 0;
}

// iOS / iPadOS: main() starts UIKit (iOSMain.mm), the engine is set up in application:didFinishLaunching. HarmonyOS: the player is a
// shared library that the HAP loads, the entry point is the NAPI module (OhosMain.cpp)
#if !defined(__ANDROID__) && !defined(CQ_PLATFORM_IOS) && !defined(__OHOS__)
int main(int argc, char** argv)
{
    Conqueror::AttachParentConsole();
    return CQ_RuntimeMain(argc, argv);
}
#endif
