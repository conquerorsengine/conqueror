#pragma once

#include "Core/Base/Base.h"
#include "Core/Assets/AssetManager/AssetManager.h"
#include "Core/Assets/AssetManager/EditorAssetManager.h"
#include "Core/Assets/AssetManager/RuntimeAssetManager.h"

#include <string>
#include <filesystem>
#include <memory>
#include <vector>

namespace Conqueror {

    // Platform-specific player settings (the Unity Player Settings platform tabs). No consoles.
    struct MacPlayerSettings
    {
        std::string BundleIdentifier;                 // com.<company>.<product> if empty
        std::string BuildNumber = "1";                // CFBundleVersion
        std::string MinimumVersion = "11.0";          // LSMinimumSystemVersion
        std::string Category = "public.app-category.games";
        std::string CameraUsage;                      // NSCameraUsageDescription (games using the camera)
        std::string MicrophoneUsage;                  // NSMicrophoneUsageDescription
    };
    struct LinuxPlayerSettings
    {
        int DisplayServer = 0;                        // 0 automatic, 1 Wayland, 2 X11 (the CQ_DISPLAY_SERVER environment variable overrides it)
    };
    struct AndroidPlayerSettings
    {
        std::string PackageName;                      // com.<company>.<product> if empty
        int VersionCode = 1;
        int Orientation = 0;                          // 0 landscape (sensor), 1 landscape, 2 portrait (sensor), 3 portrait, 4 free
        bool ARM64 = true;                            // phone / tablet / car
        bool X86_64 = true;                           // emulator, Chromebook
        std::string Keystore;                         // the debug key if empty (~/.android/debug.keystore)
        std::string KeyAlias;                         // the password is not kept in the project: CQ_ANDROID_KEYSTORE_PASS
        bool AppBundle = false;                       // Google Play: .aab (bundletool + jarsigner) instead of .apk (47)
    };
    struct IOSPlayerSettings
    {
        std::string BundleIdentifier;
        std::string BuildNumber = "1";
        int TargetDevice = 0;                         // 0 iPhone + iPad, 1 iPhone, 2 iPad
        std::string MinimumVersion = "15.0";
        int Orientation = 0;                          // 0 landscape, 1 portrait, 2 free
        std::string TeamID;                           // the signing team
        std::string CameraUsage;                      // NSCameraUsageDescription (needed for AR)
        bool RequiresARKit = false;
        bool StatusBarHidden = true;
    };
    struct WebPlayerSettings
    {
        int GraphicsAPI = 0;                          // 0 WebGL 2, 1 WebGPU
        int Template = 0;                             // 0 the default page, 1 minimal, 2 fullscreen
        int Compression = 2;                          // 0 none, 1 Gzip, 2 Brotli
        int MemoryMB = 256;                           // initial memory
        bool Threads = false;                         // SharedArrayBuffer (needs COOP / COEP headers on the server)
        bool DataCaching = true;                      // the game data is cached in the browser (IndexedDB)
    };
    struct QNXPlayerSettings
    {
        int SDP = 1;                                  // 0 SDP 7.1, 1 SDP 8.0
        int Architecture = 0;                         // 0 aarch64le, 1 x86_64 (CQ_QNX_ARCH)
        bool FillDisplay = true;                      // the window covers the screen (false: the requested size, CQ_QNX_WINDOWED)
        std::string ScreenAppID = "conqueror";        // the QNX Screen window ID (CQ_APP_ID)
    };

    // Splash screen (Unity Splash Image): logo(s) appear and fade out while the game opens; the scene
    // loads behind
    struct SplashLogoEntry
    {
        std::string Path;                             // a project-relative image
        float Duration = 2.0f;                        // seconds (fade in + hold + fade out)
    };
    struct SplashSettings
    {
        // The placement of the logos relative to the engine logo (Unity Draw Mode: All Sequential /
        // Unity Logo Below)
        enum Layout : int { Sequential = 0, EngineBelow, EngineAbove, EngineLeft, EngineRight };
        enum Motion : int { Static = 0, Dolly };      // Dolly: the logo grows slowly
        bool Show = true;
        std::string Logo;                             // the old single logo field (moved into Logos when read)
        std::vector<SplashLogoEntry> Logos;           // the project logos shown in order
        bool ShowEngineLogo = true;                   // the "Conqueror's Engine" logo
        int DrawMode = Sequential;
        int Animation = Static;
        float Duration = 2.0f;                        // the duration of the engine logo (Sequential) and the new logos
        float LogoScale = 1.0f;                       // logo size multiplier
        float BackgroundR = 0.067f, BackgroundG = 0.071f, BackgroundB = 0.086f;   // sRGB
        std::string BackgroundImage;                  // project-relative; covers the screen (empty: a solid colour)
    };

    // The built game's window (Unity: Player Settings)
    struct PlayerSettings
    {
        int Width = 1280;
        int Height = 720;
        int FullscreenMode = 0;          // 0 windowed, 1 fullscreen window (borderless), 2 exclusive fullscreen
        bool Resizable = true;
        bool VSync = true;
        bool RunInBackground = true;     // the game does not stop on focus loss (needed for multiplayer)
        std::string Icon;                // a project-relative .png
        std::string GraphicsAPI = "Auto";   // "Auto" / "OpenGL" / "Vulkan" / "Direct3D11" / "Direct3D12" / "Metal" (needs a restart)

        SplashSettings Splash;
        MacPlayerSettings Mac;
        LinuxPlayerSettings Linux;          // Linux and Steam Deck
        LinuxPlayerSettings BSD;            // FreeBSD / OpenBSD / NetBSD
        AndroidPlayerSettings Android;      // Android and Android Automotive
        IOSPlayerSettings IOS;
        WebPlayerSettings Web;
        QNXPlayerSettings QNX;
    };

    // Unity: Build Settings
    struct BuildSceneEntry
    {
        std::string Path;                // a project-relative .cqscene
        bool Enabled = true;
    };

    struct BuildSettings
    {
        std::vector<BuildSceneEntry> Scenes;   // the first enabled scene is the start scene (index 0)
        std::string OutputDirectory;           // project-relative; Builds/<Platform> if empty
        bool DevelopmentBuild = false;         // log file + console output
        // Development Build options (Unity Script Debugging / Wait For Managed Debugger, Unreal DebugGame): scripts
        // without optimisation and with debug info; when the game starts it waits for a debugger to attach
        bool ScriptDebugging = false;
        bool WaitForDebugger = false;
        // Assets assigned to an AssetBundle are not copied into the game folder (they come in the bundle; in Unity the build takes only
        // what the scenes use)
        bool ExcludeBundledAssets = false;
        // Portable game package (.cqspace): scripts compiled to machine code (C++, C, Rust, Zig) are left out instead of stopping the build
        bool PortableSkipNativeScripts = false;
    };

    // Unity Project Settings > Version Control: Git (Git LFS locks) or Perforce (Helix Core). The Check Out / Lock buttons in the
    // Inspector header and the Content Browser status badges use it
    struct VersionControlSettings
    {
        int Mode = 0;                         // 0 None, 1 Git, 2 Perforce
        std::string P4Executable = "p4";     // project-relative or a command on PATH
        std::string P4Port;                   // P4PORT (e.g. ssl:perforce.example.com:1666)
        std::string P4User;                   // P4USER
        std::string P4Client;                 // P4CLIENT (workspace)
    };

    // Unity Project Settings > XR Plug-in Management: an OpenXR headset session when the game starts (Unreal Start in VR, Godot XR > OpenXR
    // > Enabled)
    struct XRSettings
    {
        bool InitializeOnStartup = false;     // Initialize XR on Startup
        bool OpenXR = true;                   // provider: OpenXR (Monado, SteamVR, Meta Quest Link, Windows Mixed Reality ...)
        bool ARCore = false;                  // Android tab: Google ARCore (phone / tablet AR; the ARCore SDK is added to the APK)
        bool ARKit = false;                   // The iOS tab: Apple ARKit (iPhone / iPad AR; Unity Apple ARKit XR Plug-in, Unreal Apple ARKit)
    };

    struct ProjectConfig
    {
        std::string Name = "Untitled";
        std::string Organization = "MyCompany";
        std::string Version = "1.0.0";
        std::string TargetPlatform;          // "Linux", "Windows", "macOS"; empty = the platform the editor runs on (the project is portable)
        
        std::string StartScene;
        std::string AssetDirectory;
        std::string ScriptModulePath;

        PlayerSettings Player;
        BuildSettings Build;
        VersionControlSettings VersionControl;
        XRSettings XR;

        // The scenes to build (the enabled ones, in order); the start scene if the list is empty
        std::vector<std::string> GetBuildScenes() const
        {
            std::vector<std::string> scenes;
            for (const auto& s : Build.Scenes)
                if (s.Enabled && !s.Path.empty())
                    scenes.push_back(s.Path);
            if (scenes.empty() && !StartScene.empty())
                scenes.push_back(StartScene);
            return scenes;
        }
    };

    class CQ_API Project
    {
    public:
        Project();
        ~Project();

        const ProjectConfig& GetConfig() const { return m_Config; }
        ProjectConfig& GetConfig() { return m_Config; }

        static Ref<Project> GetActive() { return s_ActiveProject; }
        static void SetActive(Ref<Project> project);
        static void SetActiveRuntime(Ref<Project> project, Ref<AssetPack> assetPack = nullptr);
        
        static void ReloadScriptEngine();

        std::filesystem::path GetProjectDirectory() const { return m_ProjectDirectory; }
        void SetProjectDirectory(const std::filesystem::path& path) { m_ProjectDirectory = path; }

        static std::filesystem::path GetActiveProjectDirectory()
        {
            if (s_ActiveProject)
                return s_ActiveProject->m_ProjectDirectory;
            return "";
        }

        // The active project's .cqproj file (the existing file in the folder; otherwise
        // <Name>.cqproj)
        static std::filesystem::path GetActiveProjectFile();

        static std::filesystem::path GetAssetDirectory()
        {
            if (s_ActiveProject)
                return GetActiveProjectDirectory() / s_ActiveProject->m_Config.AssetDirectory;
            return "";
        }

        static Ref<AssetManager> GetAssetManager() { return s_AssetManager; }
        static Ref<RuntimeAssetManager> GetRuntimeAssetManager() { return std::static_pointer_cast<RuntimeAssetManager>(s_AssetManager); }

    private:
        ProjectConfig m_Config;
        std::filesystem::path m_ProjectDirectory;

        inline static Ref<Project> s_ActiveProject;
        inline static Ref<AssetManager> s_AssetManager;
    };
}
