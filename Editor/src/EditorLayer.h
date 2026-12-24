#pragma once
#include <unordered_set>

#include "Core/Layer.h"
#include "EditorState.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Panels/HierarchyPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/ConsolePanel.h"
#include "Panels/LogPanel.h"
#include "Panels/ContentBrowserPanel.h"
#include "Panels/ViewportPanel.h"
#include "Panels/GamePanel.h"
#include "Panels/LightingPanel.h"
#include "Panels/Audio/AudioMixerPanel.h"
#include "Panels/ProfilerPanel.h"
#include "Panels/MultiplayerPanel.h"
#include "Panels/BuildSettingsPanel.h"
#include "Panels/TimelinePanel.h"
#include "Panels/Animation/AnimationWindow.h"
#include "Panels/SpriteEditorPanel.h"
#include "Panels/InputActionsEditorPanel.h"
#include "Panels/TerrainPanel.h"
#include "Panels/MeshPaintTool.h"
#include "Panels/TilePalettePanel.h"
#include "Panels/AddonManagerPanel.h"
#include "Addons/AddonManager.h"
#include "Panels/ProjectSettingsPanel.h"
#include "Panels/StatsPanel.h"
#include "Panels/Animator/AnimatorPanel.h"
#include "Panels/Shader/ShaderEditorPanel.h"
#include "Panels/VisualScript/VisualScriptPanel.h"
#include "Panels/NodeAssetPanel.h"
#include "Panels/TestRunnerPanel.h"
#include "Panels/CodeEditorPanel.h"
#include "Panels/AIPanel.h"
#include "UndoRedo/UndoRedoManager.h"
#include "Panels/UIEditorPanel.h"
#include "Panels/BindWidgetsPanel.h"
#include "Panels/UIDebuggerPanel.h"
#include "Scene/Scene.h"

#include <memory>

namespace Conqueror::Editor
{
    class EditorLayer : public Layer
    {
    public:
        EditorLayer();
        virtual ~EditorLayer() = default;

        void OnAttach() override;
        void OnDetach() override;
        void OnUpdate(Timestep ts) override;
        void OnImGuiRender() override;
        void OnEvent(Event& e) override;

    private:
        void SetupDockspace();
        void RenderMenuBar();
        void RenderToolbar();
        void RenderPanels();
        
        void OnPlayButtonPressed();
        void OnPauseButtonPressed();
        void OnStopButtonPressed();

        // Menu callbacks
        void FileMenu();
        void EditMenu();
        void GameObjectMenu();
        void WindowMenu();
        void HelpMenu();
        // 364: Record records the view in front (the Viewport if it is visible and the Game is not,
        // otherwise the Game)
        bool RecordViewportInFront() const;
        bool StartRecording(bool fromViewport, std::string* error);
        // viewport_dump: every frame shown in the Viewport as a PNG (from the first frames at startup, even if the size changes;
        // 359) without stalling the GPU: every frame is copied into a pixel buffer and read and written 4 frames later (waiting
        // every frame can hide timing races in the driver, 347)
        void DumpViewportFrame();
        void FlushViewportDumpSlot(int slot, bool wait);
        std::string m_ViewportDumpDir;
        int m_ViewportDumpLeft = 0;
        int m_ViewportDumpIndex = 0;
        struct ViewportDumpSlot { uint32_t Pbo = 0; uint32_t W = 0, H = 0; int Index = -1; void* Fence = nullptr; };
        ViewportDumpSlot m_ViewportDumpSlots[4];
        int m_ViewportDumpCursor = 0;
        void BuildMenu();
        // The Godot Debug menu + Unity Code Optimization (Debug Mode): Script Debugging, Visible Collision Shapes / Navigation /
        // Paths
        void DebugMenu();
        // The window showing the report when Debug > Rendering > Run Upscaler Self-Test finishes
        void SelfTestReportWindow();
        bool m_ShowSelfTestReport = false;
        bool m_SelfTestWasRunning = false;
        // Build > Build AssetBundles (the dependencies with the Content Browser's Select Dependencies
        // collector)
        bool BuildAssetBundles();
        void SyncScriptDebugSetting();
        void SaveScriptDebugSetting();
        const void* m_ScriptDebugProject = nullptr;   // the project the setting was read for (re-read from UserSettings when it changes)
        void AddonsMenu();
        // The game scripts' input: fed from ImGui (automation included) while the Game view is
        // focused
        void FeedGameInput();
        void SetupAddonHost();
        // Add the addon's "Inserts" prefab where the camera is looking
        Entity SpawnAddonInsert(const AddonManifest& addon, const AddonInsertItem& item);

        // Edit operations
        void HandleKeyboardShortcuts();
        // 259: at startup no frames are sent to the screen until the layout settles (no cover), the window first appears
        // in its settled state
        void UpdateStartupPresent();
        // 218: Prefab Mode (Unity): the prefab is edited in its own scene stage, the changes are written into the
        // prefab file
        struct PrefabStage
        {
            bool Active = false;
            std::filesystem::path Path;
            std::shared_ptr<Scene> SavedScene;         // the scene to show on exit (the game's scene if it was opened during play)
            std::shared_ptr<Scene> SavedEditorScene;   // the edited scene (the one returned to on Stop; the prefab copies are refreshed here on exit)
            std::filesystem::path SavedScenePath;
            std::vector<std::shared_ptr<EditorCommand>> SavedUndo, SavedRedo;
            std::vector<uint64_t> CleanInstances;   // the scene copies with no difference from the prefab when opening: updated on exit
            uint64_t RootID = 0;
            bool AutoSave = true;
            bool Dirty = false;
            bool ConfirmExit = false;
            float CheckTimer = 0.0f;
            std::string SavedText;
            glm::vec3 SavedFocal{ 0.0f };
            float SavedDistance = 10.0f, SavedPitch = 0.0f, SavedYaw = 0.0f;
            int Saves = 0;
        };
        PrefabStage m_PrefabStage;
        bool OpenPrefabMode(const std::filesystem::path& path);
        bool OpenWidget(const std::filesystem::path& path);
        bool ConvertCanvasToWidget(Entity canvas, const std::string& file = {});
        void ClosePrefabMode(bool save);
        bool SavePrefabStage();
        void UpdatePrefabStage(float dt);
        void DrawPrefabStageHeader();
        bool m_StartupSettled = false;
        bool m_ThumbnailSmall = false;   // the project's Hub / start-card picture is small (a template's preview): renewed from the Game view once it has a real frame
        int m_StartupFrames = 0, m_StartupStableFrames = 0, m_StartupLayoutFrame = -1;
        float m_StartupLastW = 0.0f, m_StartupLastH = 0.0f;
        int m_StartupSplashCloseIn = 0;   // 270: the frame counter for closing the splash window after the editor appears
        // Debug > Performance Report: records the frame profiler for ~3 seconds and writes the average CPU / GPU time of every pass to a text file (0.59.3: a Windows laptop
        // with an Intel HD 620 ran the editor at 10 FPS; the report tells which passes cost the time)
        int m_PerfReportFramesLeft = 0;
        RendererAPI::DriverCalls m_PerfReportCalls;   // the driver calls when the report started
        int m_PerfReportRendered = 0;                 // frames rendered since then
        // After the recorded frames: a few more in which every driver call is timed. (Two clock reads per call made the CPU rows of the same frames 2-3
        // times as long under Wine)
        static constexpr int kPerfReportTimedFrames = 40;
        RendererAPI::DriverCalls m_PerfReportRecorded, m_PerfReportTimedStart;
        int m_PerfReportRecordedFrames = 0;
        bool m_PerfReportTiming = false;
        bool m_PerfReportWasRecording = false;
        double m_PerfReportStartTime = 0.0;   // steady clock seconds: the report ends after 240 rendered frames or 45 s
        void StartPerformanceReport();
        void FinishPerformanceReport();
        void EndPerformanceRecording();   // the rows of the report are complete
        // Debug > Performance Experiments (Liste 4): runs the scene with one setting changed at a time (post effects off, other anti-aliasing, half-resolution AO ...)
        // and writes the average GPU time of each step and its slowest passes to PerformanceExperiments.txt: on a GPU this build cannot be run on (the user's laptop) one run
        // shows which part of the frame costs what
        int m_PerfExpStep = -1;           // -1: not running
        int m_PerfExpFramesLeft = 0;      // rendered frames still to record in this step (warm-up frames first)
        int m_PerfExpWarmLeft = 0;
        double m_PerfExpStartTime = 0.0;
        bool m_PerfExpWasRecording = false;
        std::string m_PerfExpText;
        void StartPerformanceExperiments();
        void StepPerformanceExperiments();
        void EditCopy();
        void EditCut();
        void EditPaste();
        void EditDuplicate();
        void EditDelete();
        void EditSelectAll();
        void SaveUndoState();
        void TrackCreatedEntities();
        Scene* m_TrackScene = nullptr;
        size_t m_TrackCount = 0;
        uint64_t m_TrackVersion = 0;
        std::unordered_set<uint64_t> m_TrackIDs;
        void PerformUndo();
        void PerformRedo();
        void RefreshAllPanels();
        // Keeps the selection by UUID on the play / stop scene switch
        uint64_t GetSelectedEntityUUID() const;
        void RestoreSelectionByUUID(uint64_t uuid);
        void UpdateHierarchySelection();

        // Scene operations
        void NewScene();
        void ApplyNewSceneTemplate();
        // The File > New Scene window (built-in templates + the .cqscenetemplate files in the
        // project)
        void DrawNewSceneDialog();
        void DrawMessagePopup();
        void ConfirmNewScene(const std::string& choice);
        bool CreateNewScene(const std::string& choice);   // "builtin:basic" | "builtin:empty" | a template file path
        bool OpenInExternalEditor(const std::string& path);
        void OpenScene();
        bool OpenScene(const std::filesystem::path& path);
        void SaveScene();
        void SaveSceneAs();
        // Crash recovery: the auto save writes under <project>/Library/Recovery (not over the real scene file)
        std::filesystem::path GetRecoveryPath(const std::filesystem::path& scenePath) const;
        void WriteRecoverySnapshot();
        void RemoveRecoverySnapshot(const std::filesystem::path& scenePath);
        void CheckRecoverySnapshot(const std::filesystem::path& scenePath);
        void DrawRecoveryPopup();
        // Unsaved changes: ask before closing / a new scene / opening another scene
        bool HasUnsavedChanges();
        std::string NormalizedSceneText();     // the comparison text of the editor scene
        void CaptureSceneBaseline();           // the base of the unsaved-changes comparison (opening / the last save)
        bool SaveStreamedLevel(Entity root);
        void RequestNewScene();
        void RequestOpenScene(const std::filesystem::path& path);
        void DrawUnsavedChangesPopup();
        bool OnCloseRequested() override;
        void LoadRuntimeScene(const std::filesystem::path& path);
        bool WriteThumbnail(bool gameViewOnly = false);
        
        // Project operations
        void NewProject();
        void OpenProject();
        // 303: switching to another project = the editor's close flow (Prefab Mode saved and closed, an unsaved scene asked
        // about) and a restart with the new project (as in Unity / Unreal / Godot). Switching within the same process carried
        // the old project's state
        void RequestProjectSwitch(const std::filesystem::path& projectDir);
        void SaveProject();
        
        // Get the Viewport camera state
        EditorCamera* GetEditorCamera();

        // Apply the selection to all panels (hierarchy, inspector, viewport, animator ...)
        void SelectEntityEverywhere(Entity entity);
        void SyncPanelContexts();
        Scene* m_PanelSceneContext = nullptr;
        // The editor scene the undo history belongs to (the history is cleared when the scene
        // changes)
        Scene* m_UndoSceneOwner = nullptr;
        // The tool area of the default layout (below the Hierarchy): addon panels dock here as tabs
        unsigned int m_ToolsDockId = 0;
        // 247: the strip (toolbar) node and the main layout area; panels that fell into the strip as tabs are taken back
        // from there
        unsigned int m_ToolbarDockId = 0;
        unsigned int m_CentralDockId = 0;
        bool m_ResetLayout = false;
        int m_RibbonTab = 0;

        // UI automation commands (select, play, stop, focus, panel ...)
        void RegisterAutomationCommands();
        bool* FindPanelVisibilityFlag(const std::string& name);
        std::string m_PendingFocusWindow;
        bool m_ReturnToViewportOnStop = false;
        // Prefab Revert recreates the entity: applied after the inspector drawing ends (on the next frame)
        Entity m_PendingPrefabRevert;
        const Scene* m_NavPrebakedScene = nullptr;   // the editor scene whose navigation mesh was baked in advance
        // An action undoable with a scene snapshot (addons, bulk edits)
        std::function<void(const std::string&, const std::function<void()>&)> m_AddonUndoable;
        bool m_StepFrame = false;

    private:
        
        // Scene
        std::shared_ptr<Scene> m_ActiveScene;
        std::shared_ptr<Scene> m_EditorScene;
        std::shared_ptr<Scene> m_RuntimeScene; // The scene copied for Play mode
        
        // Panels
        std::unique_ptr<HierarchyPanel> m_HierarchyPanel;
        std::unique_ptr<InspectorPanel> m_InspectorPanel;
        std::unique_ptr<LogPanel> m_LogPanel;
        std::unique_ptr<ConsolePanel> m_ConsolePanel;   // terminal
        std::unique_ptr<ContentBrowserPanel> m_ContentBrowserPanel;
        std::unique_ptr<ViewportPanel> m_ViewportPanel;
        std::unique_ptr<GamePanel> m_GamePanel;
        std::unique_ptr<UIEditorPanel> m_UIEditorPanel;   // 199
        // 199 + 306: were the UI Editor / Blueprint (Visual Script) / Shader Graph open in the last frame; which of them opened
        // the Palette (bits)
        bool m_GraphEditorWasOpen[3] = { false, false, false };
        unsigned m_PaletteOpenedBy = 0;
        BindWidgetsPanel m_BindWidgetsPanel;
        bool m_ShowBindWidgets = false;
        UIDebuggerPanel m_UIDebuggerPanel;
        bool m_ShowUIDebugger = false;
        std::unique_ptr<LightingPanel> m_LightingPanel;
        std::unique_ptr<class OcclusionPanel> m_OcclusionPanel;
        std::unique_ptr<AudioMixerPanel> m_AudioMixerPanel;
        std::unique_ptr<ProfilerPanel> m_ProfilerPanel;
        std::unique_ptr<MultiplayerPanel> m_MultiplayerPanel;
        std::unique_ptr<BuildSettingsPanel> m_BuildSettingsPanel;
        std::unique_ptr<TimelinePanel> m_TimelinePanel;
        std::unique_ptr<AnimationWindow> m_AnimationWindow;   // Window > Animation (the Unity Animation window)
        std::unique_ptr<SpriteEditorPanel> m_SpriteEditorPanel;
        std::unique_ptr<InputActionsEditorPanel> m_InputActionsEditor;
        std::unique_ptr<TerrainPanel> m_TerrainPanel;
        std::unique_ptr<TilePalettePanel> m_TilePalettePanel;
        std::unique_ptr<AddonManagerPanel> m_AddonManagerPanel;
        std::unique_ptr<class ImportActivityPanel> m_ImportActivityPanel;
        bool m_ShowImportActivity = false;
        std::unique_ptr<ProjectSettingsPanel> m_ProjectSettingsPanel;
        std::unique_ptr<StatsPanel> m_StatsPanel;
        std::unique_ptr<AnimatorPanel> m_AnimatorPanel;
        std::unique_ptr<ShaderEditorPanel> m_ShaderEditorPanel;
        std::unique_ptr<VisualScriptPanel> m_VisualScriptPanel;
        std::unique_ptr<NodeAssetPanel> m_NodeAssetPanel;
        std::unique_ptr<TestRunnerPanel> m_TestRunnerPanel;
        std::unique_ptr<CodeEditorPanel> m_CodeEditorPanel;
        std::unique_ptr<AIPanel> m_AIPanel;

        // Panel visibility
        bool m_ShowHierarchy = true;
        bool m_ShowInspector = true;
        bool m_ShowLog = true;
        bool m_ShowConsole = true;
        bool m_ShowContentBrowser = true;
        bool m_ShowViewport = true;
        bool m_ShowGame = true;
        bool m_ShowLighting = true;
        bool m_ShowOcclusion = false;
        bool m_ShowAudioMixer = false;
        bool m_ShowProfiler = false;
        bool m_ShowMultiplayer = false;
        bool m_ShowBuildSettings = false;
        bool m_ShowTimeline = false;
        bool m_ShowAnimation = false;
        bool m_ShowSpriteEditor = false;
        bool m_ShowTerrain = true;
        bool m_ShowTilePalette = true;     // 306: when the editor opens, the Palette comes open as a tab next to the Terrain
        bool m_PaletteWasShown = false;
        void DockPaletteNextToTerrain();   // 282
        int m_StartupToolTabFrames = 120;  // 306: the frames to try until the front tab of the Terrain / Palette node is selected
        unsigned m_StartupToolTabNodeID = 0;  // the node the choice was made in (chosen again when the layout is rebuilt)
        void SelectStartupToolTab();
        bool m_ShowAddonManager = false;
        bool m_ShowProjectSettings = true;
        bool m_ShowStats = true;
        bool m_ShowAnimator = false;
        bool m_ShowShaderGraph = false;
        bool m_ShowNavigation = false;
        bool m_ShowAbout = false;
        bool m_ShowAIPanel = false;

        // Scene file path
        std::filesystem::path m_CurrentScenePath;
        std::string m_SceneBaseline;           // the scene text at opening / the last save
        const void* m_BaselineScene = nullptr; // the scene and path the base belongs to: the base is taken again when they change
        std::filesystem::path m_BaselinePath;
        int m_SceneBaselineDelay = 0;          // the frames left until the base is taken after the scene opens

        // New Project Popup state
        bool m_ShowNewProjectPopup = false;
        char m_NewProjectName[256] = "UntitledProject";
        char m_NewProjectLocation[256] = "";
        
        // Auto save
        float m_AutoSaveTimer = 0.0f;
        float m_SceneAutoSaveTimer = 0.0f;   // Project Settings > Editor > Auto Save
        std::filesystem::path m_RecoveryCandidate;   // the recovery copy found for the opened scene
        bool m_OpenRecoveryPopup = false;
        enum class PendingSceneAction { None, Close, NewScene, OpenScene };
        PendingSceneAction m_PendingAction = PendingSceneAction::None;
        std::filesystem::path m_PendingOpenScene;
        bool m_OpenUnsavedPopup = false;
        bool m_OpenNewSceneDialog = false;
        std::string m_NewSceneChoice = "builtin:basic";
        std::string m_PendingNewSceneChoice = "builtin:basic";
        bool m_CloseConfirmed = false;
        bool m_AutomationClosePrompt = false;   // the close question in automation too (the 283 test)
        const float m_AutoSaveInterval = 300.0f; // 5 minutes (300 seconds)
        
        // FPS tracking
        float m_FPS = 0.0f;
        float m_FrameTime = 0.0f;
        // tab_watch (380): on each of the next N frames it is checked that the window (or its "<name> (Maximized)" twin) is
        // in front
        std::string m_TabWatchWindow;
        int m_TabWatchFrames = 0;
        int m_TabWatchBad = 0;
        bool m_GameMouseCaptured = false;   // the game locked the mouse: the panels do not see the mouse
        // The window the right / middle mouse button was pressed in (the ImGui root window ID): the release belongs only
        // to that window (263)
        unsigned int m_MousePressWindow[3] = { 0, 0, 0 };
        bool m_WindowWasFocused = false;
        int m_FocusOverride = -1;            // automation: window focus (-1 the real state, 0 unfocused, 1 focused; 319 the screenshot UI)
};
}
