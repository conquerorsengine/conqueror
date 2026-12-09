#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Conqueror::Editor
{
    // File > Build Settings (like Unity): the scenes to build (order + enabled), the target
    // platform, player settings (window, fullscreen, icon), the output folder and "Build" / "Build
    // And Run".
    class BuildSettingsPanel
    {
    public:
        void OnImGuiRender(bool* open);

        // Editor: the open scene's path ("Add Open Scenes") and the project save
        void SetCurrentSceneProvider(std::function<std::filesystem::path()> fn) { m_CurrentScene = std::move(fn); }
        void SetSaveProject(std::function<void()> fn) { m_SaveProject = std::move(fn); }

        // Automation and menu
        bool StartBuild(bool run, std::string* error = nullptr);
        // One click: all platforms whose module is ready on this computer (Builds/<Platform>)
        bool StartBuildAll(std::string* error = nullptr);
        static std::vector<std::string> ReadyPlatforms();
        static std::filesystem::path DefaultOutputDir();
        static std::filesystem::path EngineBinDir();

    private:
        void DrawScenes();
        void DrawPlatforms();
        void DrawPlayerSettings();
        void DrawBuildSection();
        void MarkDirty() { m_Dirty = true; }
        void SaveIfDirty();

        std::function<std::filesystem::path()> m_CurrentScene;
        std::function<void()> m_SaveProject;
        bool m_Dirty = false;
        bool m_ShowLog = false;
        int m_DragFrom = -1;
        std::string m_Message;
        // Portable package (.cqspace) target: native scripts that cannot go into the package (rescanned every few
        // seconds)
        std::vector<std::pair<std::string, std::string>> m_PortableBlockers;
        double m_PortableScanTime = -100.0;
    };
}
