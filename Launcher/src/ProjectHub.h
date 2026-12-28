#pragma once

#include "Core/Project/EditorInstalls.h"
#include "Renderer/RHI/Texture.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

struct ImGuiViewport;

namespace Conqueror::Editor
{
    struct ProjectInfo
    {
        std::string Name;
        std::filesystem::path Path;
        std::string LastOpened;      // "YYYY-MM-DD HH:MM"
        bool Favorite = false;

        // Runtime
        bool Missing = false;
        std::string StartScene;
        std::string EditorVersion;   // version of the editor that last saved the project (.cqproj Project/EditorVersion; empty in old projects)
        std::shared_ptr<Texture2D> Thumbnail;
        bool ThumbnailTried = false;

        ProjectInfo() = default;
        ProjectInfo(const std::string& name, const std::filesystem::path& path, const std::string& lastOpened = "")
            : Name(name), Path(path), LastOpened(lastOpened) {}
    };

    // Conqueror Hub (like Unity Hub): projects, new project from a template, learning / script API reference,
    // add-on catalog and settings. The settings live in the user configuration folder (can be changed with CQ_HUB_CONFIG_DIR).
    class ProjectHub
    {
    public:
        ProjectHub();
        ~ProjectHub();

        void OnImGuiRender();

        bool ShouldClose() const { return m_ShouldClose; }
        bool HasProjectSelected() const { return m_ProjectSelected; }
        const ProjectInfo& GetSelectedProject() const { return m_SelectedProject; }
        const std::string& GetLaunchCommand() const { return m_LaunchCommand; }

        void SetProjectOpenCallback(std::function<void(const ProjectInfo&)> callback) { m_ProjectOpenCallback = std::move(callback); }

    private:
        enum class Page : int { Projects = 0, NewProject, Learn, Addons, Settings, Installs };

        void DrawSidebar(float width);
        void DrawProjectsPage();
        void DrawProjectCard(ProjectInfo& project, int index, float width, float height);
        void DrawProjectRow(ProjectInfo& project, int index);
        void DrawProjectContextMenu(ProjectInfo& project, int index);
        void DrawNewProjectPage();
        void DrawLearnPage();
        void DrawAddonsPage();
        // 387: which add-on is installed in which project (scanned when the Add-ons page opens and after an install)
        std::unordered_map<std::string, std::vector<std::string>> m_AddonInstalls;
        bool m_AddonInstallsDirty = true;
        std::string m_AddonStatus;
        bool m_AddonStatusError = false;
        void DrawSettingsPage();
        void DrawHeader(const char* title, const char* subtitle);

        // ---- Installs (47, Unity Hub "Installs"): HubInstalls.cpp
        struct ReleasesFetch
        {
            std::atomic<bool> Done{ false };
            std::vector<Installs::Release> Releases;
            std::string Error;
        };
        struct HubJob
        {
            std::shared_ptr<Installs::Job> Job;
            std::string Label;
            bool Reported = false;
        };
        void DrawInstallsPage();
        void DrawInstallRow(const Installs::Install& install, int index);
        void DrawInstallEditorModal();
        void DrawModulePicker(const Installs::Release& release, const Installs::Install* existing, std::set<std::string>& picked);
        void DrawAddModulesModal();
        void ReloadInstalls();
        void FetchReleases(bool force);
        void PollInstalls();
        bool StartInstall(const Installs::Release& release, const std::vector<std::string>& modules, std::string& error);
        bool StartAddModules(int installIndex, const std::vector<std::string>& modules, std::string& error);
        void LocateInstall();
        bool LocateInstallAt(const std::filesystem::path& dir, std::string& error);
        void CheckConquerorXUpdates();
        const Installs::Release* FindRelease(const Installs::Install& install) const;
        const Installs::Requirement& CachedRequirement(const std::string& id, const std::filesystem::path& installDir);
        int ProjectsUsing(const std::string& version) const;
        std::filesystem::path EditorForProject(const ProjectInfo& project) const;
        void RegisterInstallsAutomation();

        void OpenProject(const ProjectInfo& project);
        void AddExistingProject();
        bool CreateFromTemplate(const std::string& templateId, const std::string& name, const std::filesystem::path& location, bool open);

        void LoadConfig();
        void SaveConfig();
        void RefreshProjectStates();
        void AddToRecentProjects(const ProjectInfo& project);
        std::vector<int> VisibleProjects() const;
        void RegisterAutomation();

        static std::filesystem::path ConfigDirectory();
        std::filesystem::path m_OpenWithEditor;   // the editor chosen with "Open with" in the project's context menu (once)
        static std::string NowString();
        static std::string RelativeTime(const std::string& stamp);

    private:
        bool m_ShouldClose = false;
        bool m_ProjectSelected = false;
        ProjectInfo m_SelectedProject;
        std::function<void(const ProjectInfo&)> m_ProjectOpenCallback;
        std::string m_LaunchCommand;

        Page m_Page = Page::Projects;
        std::vector<ProjectInfo> m_Projects;
        std::string m_Search;
        int m_SortMode = 0;          // 0 last opened, 1 name, 2 path
        bool m_GridView = true;
        // Tooltips open only if the mouse really moved after the Hub opened: if the cursor already rests on a project at startup
        // the box does not appear by itself (like Unity Hub / browsers)
        // 304: if the cursor rests on a card when the Hub opens, the card is not marked with a blue frame either: until the mouse moves
        // more than a few pixels (or a click / wheel turn), no item in the Hub counts as under the cursor; during the first half second
        // after opening and while the window is moved the starting point is taken again (the window manager's placement is not a move)
        void DrawHub(ImGuiViewport* viewport);
        bool m_PointerMoved = false;
        bool m_PointerHasStart = false;
        float m_PointerStartX = 0.0f, m_PointerStartY = 0.0f;   // relative to the window
        float m_PointerViewX = 0.0f, m_PointerViewY = 0.0f;     // window position at that time
        static constexpr double kPointerSettle = 0.5;
        static constexpr int kPointerSettleFrames = 15;   // on a slow computer the first few frames alone take longer than that
        static constexpr float kPointerMoveMin = 6.0f;
        int m_HoverCard = -1, m_HoverCardNow = -1;  // automation: project card / row drawn under the cursor in the last frame
        bool m_TipShown = false, m_TipNow = false;  // automation: whether the card tooltip was open in the last frame
        int m_TipCard = -1;          // 284: the hovered project card and since when (tooltip after 0.6 s)
        double m_TipSince = 0.0;
        static constexpr double kCardTipDelay = 0.6;
        bool m_ShowMissing = true;
        float m_UIScale = 1.0f;
        std::string m_DefaultLocation;
        int m_PendingRemove = -1;
        std::string m_Status;        // footer / error line
        bool m_StatusIsError = false;

        // New project
        std::string m_TemplateId = "basic3d";
        std::string m_Industry = "Games";   // New Project: selected industry (like Unreal)
        // 403: the New Project page's layout this frame (automation: "hub layout_stable" checks it does not change while the industry stays)
        float m_LayoutCardW = 0.0f, m_LayoutPanelW = 0.0f;
        std::string m_LayoutIndustry;
        std::string m_NewName = "My Game";
        std::string m_CreatedName;      // the name created by the last "Create Project" (shown while the window closes)
        bool m_NewNameEdited = false;   // the user typed the name: automatic numbering does not change the name in the box
        int m_NewNameRefresh = 0;       // the free name at the location is checked every few frames (the file system is not scanned every frame)
        std::string m_NewLocation;
        int m_PhysicsBackend = 0;
        bool m_InstallAddons = true;

        // Learn
        int m_LearnTopic = 0;
        std::string m_ApiSearch;

        std::shared_ptr<Texture2D> m_LogoTexture;
        std::filesystem::path m_ConfigFile;

        // Installs
        std::vector<Installs::Install> m_Installs;
        int m_InstallsTab = 0;                     // 0 All, 1 Official releases, 2 Pre-releases
        std::string m_InstallsSearch;
        std::shared_ptr<ReleasesFetch> m_ReleasesFetch;
        std::vector<Installs::Release> m_Releases;
        bool m_ReleasesLoaded = false;
        std::string m_ReleasesError;
        bool m_OpenInstallModal = false;
        int m_InstallModalTab = 0;                 // 0 Official, 1 Pre-releases, 2 ConquerorX, 3 Archive
        int m_InstallPicked = -1;                  // version in m_Releases (module step)
        std::set<std::string> m_PickedModules;
        int m_AddModulesFor = -1;                  // install in m_Installs (Add modules window)
        bool m_OpenAddModulesModal = false;
        std::vector<HubJob> m_Jobs;
        std::map<std::string, Installs::Requirement> m_RequirementCache;
        bool m_ConquerorXChecked = false;
        std::string m_InstallsStatus;
        bool m_InstallsStatusError = false;

        // Template card images: Resources/Templates/Thumbnails/<id>.jpg (Tools/Templates/make_thumbnails.py), otherwise gradient + icon
        // now=false: nullptr if not loaded yet (PumpTemplateThumbnails loads them spread over frames); now=true: load at once (the selected
        // template's detail image, a single image)
        Texture2D* TemplateThumbnail(const std::string& id, bool now = false);
        Texture2D* LoadTemplateThumbnail(const std::string& id);
        // 293: template thumbnails load with a ~4 ms budget per frame from the moment the Hub opens (on the first switch to the New Project
        // page 16 images were decoded in the same frame, a freeze of 85 ms)
        void PumpTemplateThumbnails();
        bool m_TemplateThumbsReady = false;
        std::unordered_map<std::string, std::shared_ptr<Texture2D>> m_TemplateThumbs;
    };
}
