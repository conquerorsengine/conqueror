#pragma once

#include "UI/UISystem.h"

#include "Core/Application.h"
#include "Core/Layer.h"
#include "Core/Project/GamePackage.h"
#include "Scene/Scene.h"
#include "Renderer/RHI/Texture.h"
#include "Core/Project/SplashLayout.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <filesystem>
#include <vector>
#include <glm/glm.hpp>

namespace Conqueror::Runtime
{
    class RuntimeLayer : public Layer
    {
    public:
        // projectPath: the game folder (standalone build); packagePath: a portable game package (.cqspace). If both are empty, the player's start
        // screen ("Open a .cqspace" + recently opened games)
        RuntimeLayer(const std::filesystem::path& projectPath, const std::filesystem::path& packagePath = {});
        virtual ~RuntimeLayer();

        virtual void OnAttach() override;
        virtual void OnDetach() override;
        virtual void OnUpdate(Timestep ts) override;
        virtual void OnImGuiRender() override;
        virtual void OnEvent(Event& e) override;

    private:
        bool LoadProject();
        void SwitchScene(const std::filesystem::path& path);
        // Splash screen (Player Settings > Splash Image): the logos fade in and out, the first scene loads while a logo is fully visible
        void SetupSplash();
        void DrawSplash();
        // The project failed to load: a standalone build closes the game (old behaviour), a game opened from a package shows an error screen
        void ProjectLoadFailed();
        void StartProject();

        // Portable game package: opened / extracted in the background, then loaded like a project
        void BeginOpenPackage(const std::filesystem::path& package);
        void FinishOpenPackage();
        void ShowError(const std::string& title, const std::string& message);
        void ShowLauncher();
        void OpenFileDialog();
        void PollOpenRequests();
        void DrawLauncher();
        void DrawUnpacking();
        void DrawError();
        void ClearScreen();

    private:
        enum class Mode { Project, Unpacking, Launcher, Error };

        std::filesystem::path m_ProjectPath;
        std::shared_ptr<Scene> m_ActiveScene;
        UIInputState m_UIInput;
        bool m_PrevMouseDown = false;
        bool m_WindowWasFocused = false;

        SplashSettings m_SplashSettings;
        std::vector<Splash::Step> m_SplashSteps;
        std::unordered_map<std::string, std::shared_ptr<Texture2D>> m_SplashTextures;   // project-relative path -> texture ("" = engine logo)
        std::shared_ptr<Texture2D> m_SplashBackgroundImage;
        bool m_SplashActive = false;
        bool m_ProjectLoaded = false;
        float m_SplashTime = 0.0f;
        float m_SplashTotal = 0.0f;
        glm::vec3 m_SplashBackground{ 0.067f, 0.071f, 0.086f };

        Mode m_Mode = Mode::Project;
        std::string m_LoadError;                       // LoadProject's last error (shown on the error screen)
        std::filesystem::path m_PackagePath;          // the open (or opening) .cqspace
        bool m_FromLauncher = false;                  // the package was opened from the start screen: the window title / size are applied here
        GamePackage::Manifest m_Manifest;
        std::thread m_UnpackThread;
        std::atomic<bool> m_UnpackDone{ false };
        std::atomic<bool> m_UnpackCancel{ false };
        std::atomic<float> m_UnpackProgress{ 0.0f };
        bool m_UnpackOk = false;
        std::string m_UnpackError;
        std::filesystem::path m_UnpackedDir;
        std::string m_ErrorTitle;
        std::string m_ErrorText;
        std::vector<GamePackage::RecentGame> m_Recent;
        std::vector<std::filesystem::path> m_FoundGames;   // packages found in the game folders (Android: the app's Games folder)
        char m_PathInput[1024] = {};
        std::string m_LauncherMessage;
        // The file dialog (Linux: a zenity / kdialog subprocess) must not stop the frames: it runs on a separate thread; the state is shared
        // (if the dialog is still open when the player closes, the thread finishes independently of the layer)
        struct DialogState
        {
            std::mutex Mutex;
            bool Running = false;
            bool Done = false;
            std::string Result;
            std::string Error;
        };
        std::shared_ptr<DialogState> m_Dialog = std::make_shared<DialogState>();
    };
}
