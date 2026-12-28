// glad before the other headers (GLFW): the gpu_probe GL read-back calls
#ifndef GLFW_INCLUDE_NONE
    #define GLFW_INCLUDE_NONE
#endif
#include "XR/ARCore.h"
#include "XR/ARFloor.h"
#include "Renderer/SceneDepth.h"
#include "Scene/GodotNodes.h"
#include "Core/Utils/ShellCompat.h"
#include "Core/Debug/StartupTrace.h"
#include "Core/Math/Random.h"
#include "Scripting/ConquerorScript/CQSNativeBridge.h"
#include "Core/Localization/Localization.h"
#include "Panels/OcclusionPanel.h"
#include "Scene/OcclusionCulling.h"
#include "Scene/XRInteraction.h"
#include "Scene/WorldActors.h"
#include "Scene/SpriteAnimation2D.h"
#include "Scene/Signals.h"
#include "Core/Input/InputActionAssets.h"
#include "Panels/MaterialEditorUI.h"
#include "Panels/ObjectPicker.h"
#include "Panels/TreeInspector.h"
#include "Renderer/GraphicsAPIs/GLEmu/GLReflect.h"
#include "Renderer/Utilities/Renderer3D/Material.h"
#include "Renderer/EditorGrid.h"
#include "Renderer/Utilities/Renderer3D/MaterialAsset.h"
#include "Scene/MeshRendererMaterial.h"
#include "Assets/SceneTemplate.h"
#include "Assets/MaterialPreview.h"
#include "Core/Utils/ProcessRunner.h"
#include "Core/Utils/LoadingProgress.h"
#include "LoadingScreen.h"
#include "Panels/ModuleInstaller.h"
#include "UI/FontAtlas.h"
#include "UI/UIWidget.h"
#include "Timeline/TimelineSystem.h"
#include "Panels/PaletteCategories.h"
#include "UndoRedo/EntitySnapshotCommand.h"
#include "Build/AndroidSigning.h"
#include "Core/ImGui/ImGuiLayer.h"
#include "stb_image_write.h"
#include <chrono>
#include <stb_image.h>
#include <thread>
#include "Renderer/GameViewModes.h"
#include "Renderer/FasterOf.h"
#include "Renderer/LostFrames.h"
#include <yaml-cpp/yaml.h>
#include "Assets/VolumeProfileInspector.h"
#include "Assets/ShaderVariantInspector.h"
#include "Assets/AudioAssetsInspector.h"
#include "Assets/SignalReceiverInspector.h"
#include "Assets/AnimationClipInspector.h"
#include "Assets/AssetUI.h"
#include "Scene/AnimationAssets.h"
#include "Scene/Ragdoll.h"
#include "Scene/AudioOcclusion.h"
#include "Core/Assets/SimpleAsset.h"
#include "Assets/SimpleAssetInspector.h"
#include "Scripting/TestRunner.h"
#include "Renderer/SpriteAtlas.h"
#include <GLFW/glfw3.h>
#include <glad/glad.h>
#include "EditorLayer.h"
#include "Core/Base/WindowsSplash.h"
#include "Core/Input/InputGlyphs.h"
#include "AISystem/Navigation/NavAgents.h"
#include "Core/Project/ProjectSettings.h"
#include "Core/Audio/AudioEngine.h"
#include "Core/Audio/InteractiveMusic.h"
#include "Assets/GodotNodeInspectors.h"
#include "Scene/StatusIndicator.h"
#include "XR/OpenXR.h"
#include "ProjectThumbnail.h"
#include "Renderer/IBL/EnvironmentMap.h"
#include "Renderer/PathTracer.h"
#include "Core/Events/ApplicationEvent.h"
#include "Scene/BlendShapes.h"
#include "Scene/SceneManager.h"
#include "Build/BuildPipeline.h"
#include "Networking/Multiplayer/NetworkSession.h"
#include "Networking/Multiplayer/NetworkComponents.h"
#include "Scene/ComponentRegistry.h"
#include "Scripting/NativeDocs.h"
#include "Grid/GridSystem.h"
#include "Core/Serialization/PrefabSerializer.h"
#include "AssetActions.h"
#include "Assets/CubemapInspector.h"
#include "Renderer/Utilities/Renderer3D/ModelLoader.h"
#include "Scene/LevelStreaming.h"
#include "Panels/ImportActivityPanel.h"
#include "Renderer/RHI/Texture.h"
#include "Panels/AssetInspector.h"
#include "Addons/AddonHost.h"
#include "Addons/AddonManager.h"
#include "UndoRedo/SceneSnapshotCommand.h"
#include "Scene/ScenePicking.h"
#include "UI/IconNames.h"
#include "Core/Input/GameInput.h"
#include "Core/Base/Version.h"
#include "Core/PhysicsSystem/PhysicsSettings.h"
#include "Core/PhysicsSystem/Physics3D/PhysicsWorld3D.h"
#include "Core/PhysicsSystem/Physics2D/PhysicsWorld2D.h"
#include "Scripting/ConquerorScript/CQSEngine.h"
#include "Core/Console/ConsoleVariables.h"
#include "Core/Time/TimeManager.h"
#include "Scripting/ScriptContext.h"
#include "Scripting/ConquerorScript/CQSValue.h"
#include "Scripting/ScriptRuntime.h"
#include "VersionControl/VersionControl.h"
#include "Panels/VersionControlPanel.h"
#include "Build/AssetBundleBuilder.h"
#include "Core/Assets/AssetBundle.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include "Panels/GameViewSettings.h"
#include "Core/Audio/AudioMixer.h"
#include "UI/UISystem.h"
#include "Core/Application.h"
#include "Core/Input/Input.h"
#include "Renderer/RHI/Cubemap.h"
#include "Core/KeyCodes.h"
#include "Core/Serialization/SceneSerializer.h"
#include "Core/AI/AIManager.h"
#include "Core/AI/MCPServer.h"
#include "Core/AI/Providers/ApiKeyProvider.h"
#include "Core/AI/Providers/ClaudeCodeProvider.h"
#include "Networking/TCPSocket.h"
#include <future>

#include <imnodes.h>
#include "Core/Logging/Log.h"
#include "Core/Debug/DebugDraw.h"
#include "Scene/Components.h"
#include "Renderer/Renderer.h"
#include "Renderer/Renderer2D.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Core/Project/Project.h"
#include "Core/Project/ProjectSerializer.h"
#include "Core/Assets/AssetGuid.h"
#include "Core/Tiering/QualitySettings.h"
#include "Core/Utils/FileSystem.h"
#include "Core/Utils/Platform.h"
#include "Core/Automation/Automation.h"
#include "StartupHold.h"
#include "Core/Recording/Recorder.h"
#include "UI/EditorUI.h"
#include <IconsFontAwesome6.h>
#include <ImGuizmo.h>
#include <cmath>

#include <algorithm>
#include <map>
#include <imgui.h>
#include <imgui_internal.h>
#include <CQImGuiAutomation.h>
#include <cstring>
#include <nfd.h>
#include "Core/Base/NativeDialog.h"
#include <sstream>
#include "Renderer/AntiAliasing.h"
#include "Renderer/ShaderMathCheck.h"
#include "Renderer/GraphicsAPIs/GLEmu/GLEmuCommon.h"
#include "Renderer/RayTracing/RayTracingScene.h"
#include "Renderer/RayTracing/RayTracedEffects.h"
#include "Renderer/UpscalerSelfTest.h"
#include "Renderer/Upscalers/VkGLInterop.h"
#include "Renderer/Upscalers/DLSSUpscaler.h"
#include "Renderer/GraphicsAPIs/OpenGL/OpenGLShader.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/RHI/RendererAPI.h"

#if defined(CQ_PLATFORM_OHOS)
#include <unistd.h>
#include <sys/wait.h>
#include "Platform/OHOS/OHOSPlatform.h"

// HarmonyOS: the app cannot start processes; the address is opened on the ArkTS side
// (context.openLink)
static void OpenURL(const std::string& url)
{
    Conqueror::OHOS::OpenURL(url);
}
#elif defined(CQ_PLATFORM_LINUX)
#include <unistd.h>
#include <sys/wait.h>

static void OpenURL(const std::string& url)
{
    pid_t pid = fork();
    if (pid == 0)
    {
        setsid();
        execlp("xdg-open", "xdg-open", url.c_str(), nullptr);
        _exit(1);
    }
}
#endif

namespace Conqueror::Editor
{
    EditorLayer::EditorLayer()
        : Layer("EditorLayer")
    {
    }

    void EditorLayer::OnAttach()
    {
        StartupTrace::Mark("editor layer attach begins");
        CQ_CORE_INFO("EditorLayer: Creating editor scene...");
        
        // Renderer3D is now initialized by Application::Renderer::Init()
        
        // Initialize DebugDraw
        DebugDraw::Init();
        CQ_CORE_INFO("EditorLayer: DebugDraw initialized");

        // The Upscaler Self-Test reads the image from the Game view (if visible) or from the
        // Viewport
        UpscalerSelfTest::SetImageReader([this](std::vector<uint8_t>& rgba, int& width, int& height) {
            std::shared_ptr<Framebuffer> fb;
            if (m_GamePanel && m_ShowGame && m_GamePanel->IsTabVisible())
                fb = m_GamePanel->GetFramebuffer();
            if (!fb && m_ViewportPanel)
                fb = m_ViewportPanel->GetFramebuffer();
            if (!fb)
                return false;
            const auto& spec = fb->GetSpecification();
            width = (int)spec.Width;
            height = (int)spec.Height;
            if (width <= 0 || height <= 0)
                return false;
            rgba.resize((size_t)width * (size_t)height * 4);
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, 0, 0, 0, width, height, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)rgba.size(),
                                 rgba.data());
            return true;
        });

        // Console variables (r.*, t.*, stat ...): the affected scene = the active scene; "stat" opens the stats
        // panel
        ConsoleSystem::SetSceneProvider([this]() { return m_ActiveScene.get(); });
        // The Blueprint debugger of visual scripts (node traces are produced only in the editor)
        Visual::Debugger::SetEnabled(true);
        ConsoleSystem::RegisterBuiltins();
        ConsoleSystem::RegisterCommand("stat", "Statistics overlay: stat fps | unit | none", [this](const std::vector<std::string>& args) {
            const std::string what = args.empty() ? "fps" : args[0];
            m_ShowStats = what != "none";
            const float dt = std::max(1e-6f, TimeManager::GetUnscaledDeltaTime());
            return m_ShowStats ? "Stats on (FPS " + std::to_string((int)std::lround(1.0f / dt)) + ")" : std::string("Stats off");
        });
        
        // Create project and editor scene
        auto project = std::make_shared<Project>();
        Project::SetActive(project);

        m_EditorScene = std::make_shared<Scene>();
        m_ActiveScene = m_EditorScene;

        CQ_CORE_INFO("EditorLayer: Initializing panels...");

        try
        {
            // Initialize panels
            m_HierarchyPanel = std::make_unique<HierarchyPanel>(m_ActiveScene);
            CQ_CORE_INFO("EditorLayer: HierarchyPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create HierarchyPanel: {0}", e.what());
        }
        
        try
        {
            m_InspectorPanel = std::make_unique<InspectorPanel>();
            CQ_CORE_INFO("EditorLayer: InspectorPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create InspectorPanel: {0}", e.what());
        }
        
        try
        {
            m_LogPanel = std::make_unique<LogPanel>();
            m_ConsolePanel = std::make_unique<ConsolePanel>();
            CQ_CORE_INFO("EditorLayer: Log and Console panels created");

            // Hook up the log callback (called from the asynchronous log thread; LogPanel is
            // thread-safe)
            Log::SetConsoleCallback([this](const std::string& message, int level) {
                if (m_LogPanel)
                    m_LogPanel->AddMessageFromLog(message, level);
            });
            CQ_CORE_INFO("EditorLayer: Log callback registered");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create ConsolePanel: {0}", e.what());
        }
        
        try
        {
            CQ_CORE_INFO("EditorLayer: Creating ContentBrowserPanel...");
            m_ContentBrowserPanel = std::make_unique<ContentBrowserPanel>();
            m_ImportActivityPanel = std::make_unique<ImportActivityPanel>();
            // The scene / window operations of the Unity Project menu
            ContentBrowserPanel::s_FindReferencesInScene = [this](const std::string& path) {
                if (!m_ActiveScene)
                    return 0;
                const std::string rel = SceneSerializer::ToAssetPath(path);
                std::vector<Entity> found;
                m_ActiveScene->m_Registry.view<IDComponent>().each([&](auto id, auto&) {
                    Entity e{ id, m_ActiveScene.get() };
                    const std::string text = SceneSerializer::SerializeEntityToString(e);
                    if (!rel.empty() && text.find(rel) != std::string::npos)
                        found.push_back(e);
                });
                EditorState::Get().SelectMultipleEntities(found);
                if (!found.empty())
                    SelectEntityEverywhere(found.front());
                return (int)found.size();
            };
            // 394: an asset was moved / renamed in the Content Browser (the files were updated with FixAssetReferences): the open
            // scene(s) in memory, the undo history, the file path of the open scene and prefab, the project's start scene and the
            // build list follow the new path too. Otherwise the open scene kept the old path and broke the reference again when saved
            ContentBrowserPanel::s_OnAssetMoved = [this](const std::string& oldRel, const std::string& newRel) {
                std::vector<Scene*> scenes;
                auto add = [&](const std::shared_ptr<Scene>& scene) {
                    if (scene && scene != m_RuntimeScene && std::find(scenes.begin(), scenes.end(), scene.get()) == scenes.end())
                        scenes.push_back(scene.get());
                };
                add(m_EditorScene);
                add(m_ActiveScene);
                add(m_PrefabStage.SavedEditorScene);
                add(m_PrefabStage.SavedScene);
                int objects = 0;
                for (Scene* scene : scenes)
                    objects += SceneSerializer::RewriteAssetReferences(*scene, oldRel, newRel);
                UndoRedoManager::Get().OnAssetMoved(oldRel, newRel);
                for (auto* stack : { &m_PrefabStage.SavedUndo, &m_PrefabStage.SavedRedo })
                    for (auto& command : *stack)
                        if (command)
                            command->OnAssetMoved(oldRel, newRel);
                const std::filesystem::path projectDir = Project::GetActiveProjectDirectory();
                auto movedPath = [&](const std::filesystem::path& path) -> std::filesystem::path {
                    if (path.empty() || projectDir.empty())
                        return {};
                    std::error_code ec;
                    const std::string rel = std::filesystem::relative(path, projectDir, ec).generic_string();
                    bool changed = false;
                    const std::string next = SceneSerializer::ReplaceAssetPath(rel, oldRel, newRel, &changed);
                    return changed && rel.rfind(oldRel, 0) == 0 ? projectDir / next : std::filesystem::path();
                };
                if (auto p = movedPath(m_CurrentScenePath); !p.empty())
                    m_CurrentScenePath = p;
                if (auto p = movedPath(m_PrefabStage.Path); !p.empty())
                    m_PrefabStage.Path = p;
                if (auto p = movedPath(m_PrefabStage.SavedScenePath); !p.empty())
                    m_PrefabStage.SavedScenePath = p;
                // The project file (outside Assets): the start scene, the build list, the icon / splash images
                if (auto project = Project::GetActive(); project && !projectDir.empty())
                {
                    ProjectSerializer serializer(project);
                    bool changed = false;
                    const std::string text = SceneSerializer::ReplaceAssetPath(serializer.SerializeText(), oldRel, newRel, &changed);
                    if (changed && serializer.DeserializeText(text, Project::GetActiveProjectFile()))
                    {
                        serializer.Serialize(Project::GetActiveProjectFile());
                        CQ_CORE_INFO("Updated references in the project settings: {0} -> {1}", oldRel, newRel);
                    }
                }
                if (objects)
                    CQ_CORE_INFO("Updated references in {0} object(s) of the open scene: {1} -> {2}", objects, oldRel, newRel);
            };
            ContentBrowserPanel::s_OpenSceneAdditive = [this](const std::string& path) {
                if (!m_ActiveScene || !EditorState::Get().IsEditing())
                    return false;
                // Unsaved change detection compares the scene contents: a new root counts as "changed" by itself
                return LevelStreaming::LoadAdditive(*m_ActiveScene, SceneSerializer::ToAssetPath(path)) != 0xFFFFFFFFu;
            };
            ContentBrowserPanel::s_ReloadModelInScene = [this](const std::string& path) {
                ModelLoader::Invalidate(path);
                ModelLoader::Invalidate(SceneSerializer::ToAssetPath(path));
                std::error_code ec;
                const std::string canonical = std::filesystem::weakly_canonical(path, ec).string();
                std::shared_ptr<Model> reloaded;
                if (m_ActiveScene)
                    m_ActiveScene->m_Registry.view<MeshRendererComponent>().each([&](auto, MeshRendererComponent& mc) {
                        if (mc.ModelPath.empty())
                            return;
                        const std::string resolved = SceneSerializer::ResolveAssetPath(mc.ModelPath);
                        if (std::filesystem::weakly_canonical(resolved, ec).string() != canonical)
                            return;
                        if (!reloaded)
                        {
                            ModelLoader::Invalidate(mc.ModelPath);
                            ModelLoader::Invalidate(resolved);
                            reloaded = ModelLoader::Load(resolved);
                        }
                        if (reloaded)
                            mc.ModelData = reloaded;
                    });
                if (!reloaded)
                    ModelLoader::Load(path);
            };
            ContentBrowserPanel::s_OpenAddonManager = [this](const std::string& id) {
                m_ShowAddonManager = true;
                if (m_AddonManagerPanel)
                    m_AddonManagerPanel->Select(id, false);
            };
            ContentBrowserPanel::s_OpenScriptProject = [this]() {
                const std::string dir = Project::GetActive() ? Project::GetActiveProjectDirectory().string() : std::string();
                if (!dir.empty() && OpenInExternalEditor(dir))
                    return;
                if (m_CodeEditorPanel)
                    m_CodeEditorPanel->GetIsOpen() = true;
            };
            CubemapInspector::s_UseAsSkybox = [this](const std::string& path) {
                if (!m_ActiveScene)
                    return;
                if (auto cube = Cubemap::CreateFromEquirectangular(path, 512); cube && cube->GetRendererID())
                {
                    m_ActiveScene->SetSkybox(cube);
                    m_ActiveScene->InvalidateReflectionProbes();
                }
            };
            ContentBrowserPanel::s_OpenImportActivity = [this](const std::string& filter) {
                m_ShowImportActivity = true;
                if (m_ImportActivityPanel)
                    m_ImportActivityPanel->SetFilter(filter);
            };
            CQ_CORE_INFO("EditorLayer: ContentBrowserPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create ContentBrowserPanel: {0}", e.what());
        }
        
        try
        {
            CQ_CORE_INFO("EditorLayer: Creating ViewportPanel...");
            m_ViewportPanel = std::make_unique<ViewportPanel>();
            // The idle hold (no redraw while nothing changes) is off in automated runs: every test measures drawn frames; the tests of the hold itself turn it on
            m_ViewportPanel->SetIdleHold(!Automation::IsActive());
            m_ViewportPanel->SetContext(m_ActiveScene);
            m_ViewportPanel->SetSelectionCallback([this](Entity entity, bool additive) {
                if (additive && entity)
                {
                    EditorState::Get().ToggleEntitySelection(entity);
                    Entity primary = EditorState::Get().GetSelectedEntity();
                    auto keep = EditorState::Get().GetSelectedEntities();
                    SelectEntityEverywhere(primary);
                    if (keep.size() > 1)
                        EditorState::Get().SelectMultipleEntities(keep);
                }
                else
                {
                    SelectEntityEverywhere(entity);
                }
            });
            CQ_CORE_INFO("EditorLayer: ViewportPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create ViewportPanel: {0}", e.what());
        }

        try
        {
            CQ_CORE_INFO("EditorLayer: Creating GamePanel...");
            m_GamePanel = std::make_unique<GamePanel>();
            m_GamePanel->SetContext(m_ActiveScene);
            // 199: UI Editor (like the UMG Designer): a tab next to the Viewport / Game
            m_UIEditorPanel = std::make_unique<UIEditorPanel>();
            m_UIEditorPanel->SetContext(m_ActiveScene);
            m_UIEditorPanel->OnSelect = [this](Entity e) { SelectEntityEverywhere(e); };
            m_UIDebuggerPanel.OnSelect = [this](Entity e) { SelectEntityEverywhere(e); };
            m_UIEditorPanel->OnDeleteSelected = [this]() { EditDelete(); };
            m_UIEditorPanel->OnOpenAnimations = [this]() { m_ShowTimeline = true; };
            m_UIEditorPanel->OnOpenGraph = [this](Entity canvas) {
                // The canvas's visual script (.cqgraph): the graph in the Visual Script component; otherwise the Visual Script
                // window opens
                if (!m_VisualScriptPanel)
                    return;
                if (canvas.HasComponent<ConquerorScriptComponent>())
                    for (const auto& s : canvas.GetComponent<ConquerorScriptComponent>().Scripts)
                        if (std::filesystem::path(s.ScriptPath).extension() == ".cqgraph")
                        {
                            const std::filesystem::path p = std::filesystem::path(s.ScriptPath).is_absolute() ? std::filesystem::path(s.ScriptPath)
                                                                                                                : Project::GetActiveProjectDirectory() / s.ScriptPath;
                            m_VisualScriptPanel->Open(p);
                            break;
                        }
                m_VisualScriptPanel->GetIsOpen() = true;
            };
            HierarchyPanel::s_OpenInUIEditor = [this](Entity e) {
                if (!m_UIEditorPanel || !m_UIEditorPanel->Open(e))
                    return false;
                SelectEntityEverywhere(e);
                return true;
            };
            CQ_CORE_INFO("EditorLayer: GamePanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create GamePanel: {0}", e.what());
        }

        try
        {
            CQ_CORE_INFO("EditorLayer: Creating LightingPanel...");
            m_LightingPanel = std::make_unique<LightingPanel>();
            m_OcclusionPanel = std::make_unique<OcclusionPanel>();
            m_AudioMixerPanel = std::make_unique<AudioMixerPanel>();
            m_ProfilerPanel = std::make_unique<ProfilerPanel>();
            m_MultiplayerPanel = std::make_unique<MultiplayerPanel>();
            m_MultiplayerPanel->SetRequestPlay([this]() { if (EditorState::Get().IsEditing()) OnPlayButtonPressed(); });
            m_TimelinePanel = std::make_unique<TimelinePanel>();
            m_AnimationWindow = std::make_unique<AnimationWindow>();
            AnimationClipInspector::s_OpenWindow = [this](const std::string& path) {
                if (!m_AnimationWindow)
                    return;
                m_AnimationWindow->OpenClip(path);
                m_ShowAnimation = true;
                m_PendingFocusWindow = "###AnimationWindow";
            };
            AnimationClipInspector::s_ClipChanged = [this]() {
                if (m_AnimationWindow)
                    m_AnimationWindow->InvalidateClip();
            };
            m_BuildSettingsPanel = std::make_unique<BuildSettingsPanel>();
            m_BuildSettingsPanel->SetCurrentSceneProvider([this]() { return m_CurrentScenePath; });
            m_BuildSettingsPanel->SetSaveProject([this]() { if (EditorState::Get().IsEditing()) SaveProject(); });
            m_SpriteEditorPanel = std::make_unique<SpriteEditorPanel>();
            m_InputActionsEditor = std::make_unique<InputActionsEditorPanel>();
            // Input Actions asset: "Edit Asset" in the Inspector and a double click in the Content Browser open
            // this window
            InspectorPanel::s_OpenInputActions = [this](const std::string& path) {
                if (m_InputActionsEditor && m_InputActionsEditor->Open(path))
                    m_PendingFocusWindow = "###InputActionsEditor";
            };
            m_TerrainPanel = std::make_unique<TerrainPanel>();
            m_TerrainPanel->SetContext(m_ActiveScene.get());
            m_AddonManagerPanel = std::make_unique<AddonManagerPanel>();
            m_TilePalettePanel = std::make_unique<TilePalettePanel>();
            m_TilePalettePanel->SetContext(m_ActiveScene.get());
            m_TilePalettePanel->SetSceneRef(m_ActiveScene);
            TilePalettePanel::s_OpenPanel = [this]() { m_ShowTilePalette = true; Palette::SetCategory(Palette::Tiles); m_PendingFocusWindow = "###TilePalette"; };
            // 199: the link of the universal Palette to the editors
            {
                auto& hooks = Palette::GetHooks();
                hooks.UIEditorOpen = [this]() { return m_UIEditorPanel && m_UIEditorPanel->IsOpen() && m_UIEditorPanel->GetCanvasEntity(); };
                hooks.AddUI = [this](const std::string& item) { if (m_UIEditorPanel) m_UIEditorPanel->AddElement(item); };
                hooks.BlueprintOpen = [this]() { return m_VisualScriptPanel && m_VisualScriptPanel->HasOpenGraph(); };
                hooks.AddBlueprintNode = [this](const std::string& id) { if (m_VisualScriptPanel) m_VisualScriptPanel->QueuePaletteNode(id); };
                // The Shader Graph window is visible with m_ShowShaderGraph (no close button); while hidden the loaded material does
                // not count as "open"
                hooks.ShaderOpen = [this]() { return m_ShowShaderGraph && m_ShaderEditorPanel && m_ShaderEditorPanel->HasOpenGraph(); };
                hooks.AddShaderNode = [this](int type) { if (m_ShaderEditorPanel) m_ShaderEditorPanel->QueuePaletteNode(type); };
            }
            AudioAssetsInspector::SetOpenMixerWindow([this]() { m_ShowAudioMixer = true; });
            if (auto* receiverInfo = ComponentRegistry::Find("SignalReceiverComponent"))
                receiverInfo->ExtraInspector = &SignalReceiverInspector::Draw;
            if (auto* volumeInfo = ComponentRegistry::Find("PostProcessVolumeComponent"))
                volumeInfo->ExtraInspector = &VolumeProfileInspector::DrawVolumeExtra;
            if (auto* tilemapInfo = ComponentRegistry::Find("TilemapComponent"))
                tilemapInfo->ExtraInspector = &TilePalettePanel::DrawTilemapInspector;
            if (auto* preloaderInfo = ComponentRegistry::Find("ResourcePreloaderComponent"))
                preloaderInfo->ExtraInspector = &GodotNodeInspectors::DrawResourcePreloader;
            if (auto* trayInfo = ComponentRegistry::Find("StatusIndicatorComponent"))
                trayInfo->ExtraInspector = &GodotNodeInspectors::DrawStatusIndicator;
            if (auto* globalsInfo = ComponentRegistry::Find("ShaderGlobalsOverrideComponent"))
                globalsInfo->ExtraInspector = &GodotNodeInspectors::DrawShaderGlobalsOverride;
            if (auto* treeInfo = ComponentRegistry::Find("TreeComponent"))
                treeInfo->ExtraInspector = &DrawTreeInspector;
            // Blend Shapes: a slider for every blend shape of the model (Unity Skinned Mesh Renderer >
            // BlendShapes)
            if (auto* blendInfo = ComponentRegistry::Find("BlendShapesComponent"))
                blendInfo->ExtraInspector = [](Entity e) {
                    Scene* scene = e.GetScene();
                    const std::vector<std::string>* names = scene ? BlendShapes::Names(*scene, (uint32_t)e) : nullptr;
                    if (!names)
                    {
                        ImGui::TextDisabled("The model has no blend shapes (morph targets).");
                        return;
                    }
                    auto& bs = e.GetComponent<BlendShapesComponent>();
                    static char s_Filter[64] = {};
                    if (names->size() > 12)
                    {
                        ImGui::SetNextItemWidth(-1.0f);
                        ImGui::InputTextWithHint("##bsfilter", ICON_FA_MAGNIFYING_GLASS " Filter blend shapes", s_Filter, sizeof(s_Filter));
                    }
                    std::string filter = s_Filter;
                    std::transform(filter.begin(), filter.end(), filter.begin(), ::tolower);
                    for (const auto& name : *names)
                    {
                        if (!filter.empty())
                        {
                            std::string lower = name;
                            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
                            if (lower.find(filter) == std::string::npos)
                                continue;
                        }
                        float value = 0.0f;
                        BlendShapeWeight* slot = nullptr;
                        for (auto& w : bs.Weights)
                            if (w.Name == name) { slot = &w; value = w.Weight; }
                        ImGui::PushID(name.c_str());
                        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
                        if (ImGui::SliderFloat("##w", &value, 0.0f, 1.0f, "%.2f"))
                        {
                            if (slot) slot->Weight = value;
                            else bs.Weights.push_back({ name, value });
                        }
                        ImGui::SameLine();
                        ImGui::TextUnformatted(name.c_str());
                        ImGui::PopID();
                    }
                };
            // Animation component: the Unity "Animations" list (the clips chosen with AnimationPlay(object, "Name")) +
            // a window
            if (auto* animInfo = ComponentRegistry::Find("AnimationPlayerComponent"))
                animInfo->ExtraInspector = [this](Entity e) {
                    auto& a = e.GetComponent<AnimationPlayerComponent>();
                    UI::SubHeader("Animations");
                    for (size_t i = 0; i < a.Clips.size(); ++i)
                    {
                        ImGui::PushID((int)i);
                        if (ImGui::SmallButton(ICON_FA_XMARK "##removeclip"))
                        {
                            a.Clips.erase(a.Clips.begin() + (std::ptrdiff_t)i);
                            ImGui::PopID();
                            break;
                        }
                        ImGui::SameLine();
                        std::string clip = a.Clips[i];
                        if (AssetUI::AssetSlot("##animclip", "Animation Clip", { PropertyClips::Extension }, clip))
                            a.Clips[i] = clip;
                        ImGui::PopID();
                    }
                    if (ImGui::Button(ICON_FA_PLUS " Add Clip##AnimComponentAddClip"))
                        a.Clips.emplace_back();
                    ImGui::SameLine();
                    if (ImGui::Button(ICON_FA_CLAPPERBOARD " Open Animation Window##AnimComponentOpen"))
                    {
                        m_ShowAnimation = true;
                        m_PendingFocusWindow = "###AnimationWindow";
                    }
                };
            // Sprite Resolver (Unity 2D Animation): the category / label drop-downs of the library
            if (auto* resolverInfo = ComponentRegistry::Find("SpriteResolverComponent"))
                resolverInfo->ExtraInspector = [](Entity e) {
                    if (!e.GetScene())
                        return;
                    auto& r = e.GetComponent<SpriteResolverComponent>();
                    const std::string lib = SpriteAnimation2D::FindLibraryAsset(*e.GetScene(), (entt::entity)e);
                    if (lib.empty())
                    {
                        UI::InfoBox("No Sprite Library on this object or its parents.", UI::InfoType::Warning);
                        return;
                    }
                    const auto categories = SpriteAnimation2D::Categories(lib);
                    UI::BeginProperty("Pick Category", "Categories in the Sprite Library Asset");
                    if (ImGui::BeginCombo("##resolverCategory", r.Category.c_str()))
                    {
                        for (const auto& c : categories)
                            if (ImGui::Selectable(c.c_str(), c == r.Category))
                            {
                                r.Category = c;
                                r.LabelIndex = -1;
                                const auto labels = SpriteAnimation2D::Labels(lib, c);
                                if (!labels.empty())
                                    r.Label = labels.front();
                            }
                        ImGui::EndCombo();
                    }
                    UI::EndProperty();
                    const auto labels = SpriteAnimation2D::Labels(lib, r.Category);
                    UI::BeginProperty("Pick Label", "Labels in this category");
                    if (ImGui::BeginCombo("##resolverLabel", r.Label.c_str()))
                    {
                        for (const auto& l : labels)
                            if (ImGui::Selectable(l.c_str(), l == r.Label))
                            {
                                r.Label = l;
                                r.LabelIndex = -1;
                            }
                        ImGui::EndCombo();
                    }
                    UI::EndProperty();
                };
            // Mesh Paint: the brush settings in the Vertex Paint component inspector, painting in
            // the viewport
            MeshPaintTool::Get().SetSceneProvider([this]() { return m_ActiveScene; });
            if (auto* paintInfo = ComponentRegistry::Find("VertexPaintComponent"))
                paintInfo->ExtraInspector = [](Entity e) { MeshPaintTool::Get().DrawInspector(e); };
            // An additively opened scene (Open Scene Additive / Level Streaming): not saved into the main scene; Save Level
            // writes to its own file
            if (auto* levelInfo = ComponentRegistry::Find("StreamedLevelComponent"))
                levelInfo->ExtraInspector = [this](Entity e) {
                    const auto& level = e.GetComponent<StreamedLevelComponent>();
                    UI::InfoBox(("Objects under this root belong to " + level.Source +
                                 ". Saving this scene does not store them; Save Level writes them back to their own scene file.").c_str(),
                                UI::InfoType::Info);
                    const float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
                    ImGui::BeginDisabled(!EditorState::Get().IsEditing());
                    if (ImGui::Button(ICON_FA_FLOPPY_DISK " Save Level", ImVec2(w, 0)))
                        SaveStreamedLevel(e);
                    ImGui::SameLine();
                    if (ImGui::Button(ICON_FA_XMARK " Unload Level", ImVec2(w, 0)))
                    {
                        EditorState::Get().ClearSelection();
                        m_ActiveScene->DestroyEntity(e);
                    }
                    ImGui::EndDisabled();
                };
            if (auto* prefabInfo = ComponentRegistry::Find("PrefabInstanceComponent"))
                prefabInfo->ExtraInspector = [this](Entity e) {
                    const std::string& prefab = e.GetComponent<PrefabInstanceComponent>().Prefab;
                    std::error_code ec;
                    const auto resolved = PrefabSerializer::Resolve(prefab);
                    const bool exists = std::filesystem::exists(resolved, ec);
                    if (!exists)
                        UI::InfoBox("Prefab asset is missing. Apply recreates it.", UI::InfoType::Warning);
                    const float w = (ImGui::GetContentRegionAvail().x - 3.0f * ImGui::GetStyle().ItemSpacing.x) / 4.0f;
                    ImGui::BeginDisabled(!exists);
                    if (ImGui::Button(ICON_FA_MAGNIFYING_GLASS " Select", ImVec2(w, 0)) && m_ContentBrowserPanel)
                    {
                        m_ContentBrowserPanel->Reveal(resolved);
                        m_ShowContentBrowser = true;
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    // Like the Unity Overrides: Apply / Revert off if there are no changes (if the asset is missing Apply
                    // recreates it)
                    const bool overrides = PrefabSerializer::HasOverrides(e);
                    ImGui::BeginDisabled(!overrides);
                    if (UI::AccentButton(ICON_FA_UPLOAD " Apply", ImVec2(w, 0)))
                        PrefabSerializer::ApplyInstance(e);
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
                        ImGui::SetTooltip(overrides ? "Write this instance (and its children) back to the prefab asset" : "This instance has no changes to apply");
                    ImGui::SameLine();
                    ImGui::BeginDisabled(!exists || !overrides);
                    if (ImGui::Button(ICON_FA_ROTATE_LEFT " Revert", ImVec2(w, 0)))
                        m_PendingPrefabRevert = e;
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (ImGui::Button(ICON_FA_BOX_OPEN " Unpack", ImVec2(w, 0)))
                        e.RemoveComponent<PrefabInstanceComponent>();
                };
            if (m_ViewportPanel)
                m_ViewportPanel->SetToolHook([this](const ViewportToolContext& ctx) {
                    if (MeshPaintTool::Get().OnViewportTool(ctx))
                        return true;
                    if (m_ShowTerrain && m_TerrainPanel && m_TerrainPanel->OnViewportTool(ctx))
                        return true;
                    return m_ShowTilePalette && m_TilePalettePanel && m_TilePalettePanel->OnViewportTool(ctx);
                });
            InspectorPanel::s_SharedScene = [this]() { return m_ActiveScene; };
            InspectorPanel::s_SaveCanvasAsWidget = [this](Entity canvas) { ConvertCanvasToWidget(canvas); };
            InspectorPanel::s_OpenCodeEditor = [this](const std::string& path) {
                if (std::filesystem::path(path).extension() != ".cqgraph" && OpenInExternalEditor(path))
                    return;
                if (std::filesystem::path(path).extension() == ".cqgraph" && m_VisualScriptPanel)
                {
                    m_VisualScriptPanel->Open(path);
                    m_VisualScriptPanel->GetIsOpen() = true;
                }
                else if (m_CodeEditorPanel)
                {
                    m_CodeEditorPanel->OpenFile(path);
                    m_CodeEditorPanel->GetIsOpen() = true;
                }
            };
            InspectorPanel::s_OpenSpriteEditor = [this](const std::string& path) {
                if (m_SpriteEditorPanel && m_SpriteEditorPanel->Open(path))
                    m_ShowSpriteEditor = true;
                else if (m_SpriteEditorPanel)
                    m_ShowSpriteEditor = true; // the unsaved change confirmation in the panel
            };
            m_LightingPanel->SetContext(m_ActiveScene);
            m_LightingPanel->SetSelectionCallback([this](Entity e) { SelectEntityEverywhere(e); });
            CQ_CORE_INFO("EditorLayer: LightingPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create LightingPanel: {0}", e.what());
        }

        try
        {
            CQ_CORE_INFO("EditorLayer: Creating ProjectSettingsPanel...");
            m_ProjectSettingsPanel = std::make_unique<ProjectSettingsPanel>();
            m_ProjectSettingsPanel->SetContext(m_ActiveScene);
            CQ_CORE_INFO("EditorLayer: ProjectSettingsPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create ProjectSettingsPanel: {0}", e.what());
        }

        try
        {
            AI::AIManager::Get().Init();
            // 267: the editor's MCP server (for external agents) starts if the user turned it on; it does not start
            // in automation tests
            if (!std::getenv("CQ_AUTOMATION"))
            {
                bool mcpOn = false;
                uint16_t mcpPort = AI::MCPServer::DefaultPort;
                AI::MCPServer::Get().LoadSettings(mcpOn, mcpPort);
                std::string mcpError;
                if (mcpOn && !AI::MCPServer::Get().Start(mcpPort, mcpError))
                    CQ_CORE_WARN("MCP server: {0}", mcpError);
            }
            m_AIPanel = std::make_unique<AIPanel>();
            m_AIPanel->SetContext(m_ActiveScene);
            m_StatsPanel = std::make_unique<StatsPanel>();
            // The screen's refresh rate until the measurement is ready (with vsync the editor runs at this rate): Stats is not empty on
            // the first frame (259)
            if (GLFWmonitor* monitor = glfwGetPrimaryMonitor())
                if (const GLFWvidmode* mode = glfwGetVideoMode(monitor); mode && mode->refreshRate > 0)
                    m_StatsPanel->SetEstimate((float)mode->refreshRate);
            if (m_ViewportPanel)
                m_ViewportPanel->SetStatsPanel(m_StatsPanel.get(), &m_ShowStats);
            if (m_GamePanel)
                m_GamePanel->SetStatsPanel(m_StatsPanel.get());
            CQ_CORE_INFO("EditorLayer: StatsPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create StatsPanel: {0}", e.what());
        }

        try
        {
            m_AnimatorPanel = std::make_unique<AnimatorPanel>();
            m_AnimatorPanel->SetContext(m_ActiveScene.get());
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create AnimatorPanel: {0}", e.what());
        }

        try
        {
            CQ_CORE_INFO("EditorLayer: Creating ShaderEditorPanel...");
            m_ShaderEditorPanel = std::make_unique<ShaderEditorPanel>();
            m_ShaderEditorPanel->SetContext(m_ActiveScene.get());
            // Scene template Snapshot: the Game view (if there is a camera), otherwise the Scene
            // view
            SceneTemplates::SetSnapshotProvider([this](const std::filesystem::path& out) {
                std::shared_ptr<Framebuffer> fb;
                if (m_GamePanel && m_GamePanel->HasCamera() && m_GamePanel->GetViewportSize().x > 1.0f && m_GamePanel->GetViewportSize().y > 1.0f)
                    fb = m_GamePanel->GetFramebuffer();
                if (!fb && m_ViewportPanel && m_ViewportPanel->GetViewportSize().x > 1.0f)
                    fb = m_ViewportPanel->GetFramebuffer();
                if (!fb)
                    return false;
                const auto& spec = fb->GetSpecification();
                return WriteProjectThumbnail(fb->GetColorAttachmentRendererID(0), spec.Width, spec.Height, out, 640, 360);
            });
            // Shader Variant Collection "Add Shaders Used In Scene": the material files and code shaders in the
            // scene
            ShaderVariantInspector::SetSceneProvider([this]() {
                std::vector<std::string> out;
                if (!m_ActiveScene)
                    return out;
                auto add = [&](const std::string& p) {
                    if (p.empty()) return;
                    std::string rel = AssetUI::ToProjectRelative(p);
                    if (std::find(out.begin(), out.end(), rel) == out.end()) out.push_back(rel);
                };
                m_ActiveScene->m_Registry.view<MeshRendererComponent>().each([&](auto, MeshRendererComponent& mr) {
                    add(mr.MaterialPath);
                    if (mr.MaterialInstance) add(mr.MaterialInstance->ShaderPath);
                });
                return out;
            });
            // The object picker's "Scene" tab: the files the open scene uses
            ObjectPicker::SetSceneProvider([this]() {
                std::vector<std::string> out;
                if (!m_ActiveScene)
                    return out;
                auto& reg = m_ActiveScene->m_Registry;
                for (auto e : reg.view<MeshRendererComponent>())
                {
                    auto& mr = reg.get<MeshRendererComponent>(e);
                    if (!mr.MaterialPath.empty()) out.push_back(mr.MaterialPath);
                    if (mr.MaterialInstance)
                        for (const auto* t : { &mr.MaterialInstance->AlbedoMap, &mr.MaterialInstance->NormalMap, &mr.MaterialInstance->EmissionMap })
                            if (*t && !(*t)->GetPath().empty()) out.push_back((*t)->GetPath());
                }
                for (auto e : reg.view<SpriteRendererComponent>())
                    if (auto& t = reg.get<SpriteRendererComponent>(e).Texture; t && !t->GetPath().empty())
                        out.push_back(t->GetPath());
                for (auto e : reg.view<BoxColliderComponent>())
                    if (auto& p = reg.get<BoxColliderComponent>(e).PhysicsMaterial; !p.empty()) out.push_back(p);
                for (auto e : reg.view<SphereColliderComponent>())
                    if (auto& p = reg.get<SphereColliderComponent>(e).PhysicsMaterial; !p.empty()) out.push_back(p);
                for (auto e : reg.view<CapsuleColliderComponent>())
                    if (auto& p = reg.get<CapsuleColliderComponent>(e).PhysicsMaterial; !p.empty()) out.push_back(p);
                for (auto& p : out)
                    p = std::filesystem::path(p).lexically_normal().string();
                return out;
            });
            MaterialEditorUI::SetOpenGraphCallback([this](const std::string& materialPath) {
                m_ShowShaderGraph = true;
                if (m_ShaderEditorPanel)
                    m_ShaderEditorPanel->SetMaterialAsset(materialPath);
                ImGui::SetWindowFocus("Shader Graph Editor");
            });
            CQ_CORE_INFO("EditorLayer: ShaderEditorPanel created");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create ShaderEditorPanel: {0}", e.what());
        }

        try
        {
            CQ_CORE_INFO("EditorLayer: Creating CodeEditorPanel...");
            m_CodeEditorPanel = std::make_unique<CodeEditorPanel>();
            m_CodeEditorPanel->OnFileSaved = [](const std::filesystem::path& path) {
                if (EditorState::Get().IsEditing())
                    return;
                if (auto* rt = Scripting::ScriptRuntimes::ForPath(path.string()))
                    rt->HotReload(path.string(), nullptr);
            };
            CQ_CORE_INFO("EditorLayer: CodeEditorPanel created");
            m_TestRunnerPanel = std::make_unique<TestRunnerPanel>();
            m_TestRunnerPanel->OnEnterPlay = [this]() { if (EditorState::Get().IsEditing()) OnPlayButtonPressed(); };
            m_TestRunnerPanel->OnOpenScript = [](const std::string& path) { if (InspectorPanel::s_OpenCodeEditor) InspectorPanel::s_OpenCodeEditor(path); };
            // Window > Version Control: "Reload Scene" if Pull / Switch / Revert changes the open scene's file
            VersionControlPanel::Get().CurrentScenePath = [this]() { return m_CurrentScenePath.string(); };
            VersionControlPanel::Get().ReloadScene = [this]() { if (!m_CurrentScenePath.empty()) OpenScene(m_CurrentScenePath); };
            SimpleAssetInspector::RegisterExtra("PhysicsAsset", [](const std::string& path, SimpleAssets::Data& data) {
                if (ImGui::Button(ICON_FA_PERSON_FALLING "  Generate Bodies From Preview Model"))
                {
                    data.Tables["Bodies"].clear();
                    for (const auto& bone : RagdollBoneNames(data.Str("Preview Model")))
                        data.Tables["Bodies"].push_back({ bone, "0", "0", "0", "0" });
                    if (const auto* def = SimpleAssets::ForKind("PhysicsAsset"))
                        SimpleAssets::Save(path, *def, data);
                }
            });
            SimpleAssetInspector::RegisterExtra("PoseAsset", [](const std::string& path, SimpleAssets::Data& data) {
                if (ImGui::Button(ICON_FA_CAMERA "  Capture Pose") && !data.Str("Pose Name").empty())
                    AnimationAssets::CapturePose(path, data.Str("Model"), data.Str("Clip"), data.Float("Time"), data.Str("Pose Name"));
                if (const auto clips = AnimationAssets::ClipNames(data.Str("Model")); !clips.empty())
                {
                    std::string list;
                    for (const auto& c : clips)
                        list += (list.empty() ? "" : ", ") + c;
                    ImGui::TextDisabled("Clips: %s", list.c_str());
                }
            });
            SimpleAssetInspector::RegisterExtra("Skeleton", [](const std::string&, SimpleAssets::Data& data) {
                const auto bones = AnimationAssets::BoneNames(data.Str("Model"));
                ImGui::Text("%d bones", (int)bones.size());
                for (const auto& b : bones)
                    ImGui::BulletText("%s", b.c_str());
            });
            SimpleAssetInspector::RegisterExtra("SavedSearch", [this](const std::string&, SimpleAssets::Data& data) {
                if (ImGui::Button(ICON_FA_MAGNIFYING_GLASS "  Run Search") && m_ContentBrowserPanel)
                    m_ContentBrowserPanel->SetSearch(data.Str("Query"));
            });
            m_NodeAssetPanel = std::make_unique<NodeAssetPanel>();
            NodeAssetPanel::s_Open = [this](const std::string& path) {
                m_NodeAssetPanel->Open(path);
                m_NodeAssetPanel->GetIsOpen() = true;
            };
            m_VisualScriptPanel = std::make_unique<VisualScriptPanel>();
            m_VisualScriptPanel->OnFileSaved = m_CodeEditorPanel->OnFileSaved;

            if (m_ContentBrowserPanel)
            {
                m_ContentBrowserPanel->SetSpriteEditorCallback([](const std::filesystem::path& path) {
                    if (InspectorPanel::s_OpenSpriteEditor)
                        InspectorPanel::s_OpenSpriteEditor(path.string());
                });
                m_ContentBrowserPanel->SetFileOpenCallback([this](const std::filesystem::path& path) {
                    std::string ext = path.extension().string();
                    if (ext == ".cqscene")
                    {
                        RequestOpenScene(path);
                    }
                    else if (ext == ".cqprefab" && m_ActiveScene)
                    {
                        // Double click: Prefab Mode as in Unity (the prefab is edited in its own stage). To put it in the
                        // scene: drag and drop
                        OpenPrefabMode(path);
                    }
                    else if (ext == UIWidgets::Extension && m_ActiveScene)
                        OpenWidget(path);   // 199: the widget in its own stage, in the UI Editor
                    else if (ext == ".cqcont")
                    {
                        if (m_AnimatorPanel)
                        {
                            m_AnimatorPanel->OpenController(path.string());
                            m_AnimatorPanel->SetOpen(true);
                        }
                    }
                    else if (ext == ".cqgraph" && m_VisualScriptPanel)
                    {
                        m_VisualScriptPanel->Open(path);
                        m_VisualScriptPanel->GetIsOpen() = true;
                    }
                    else if (ext == ".cqsearch" && m_ContentBrowserPanel)
                    {
                        SimpleAssets::Data data;
                        if (SimpleAssets::Load(path.string(), data))
                            m_ContentBrowserPanel->SetSearch(data.Str("Query"));
                    }
                    else if (NodeAssetPanel::IsNodeAsset(path) && m_NodeAssetPanel)
                    {
                        m_NodeAssetPanel->Open(path);
                        m_NodeAssetPanel->GetIsOpen() = true;
                    }
                    else if (ext == InputActionAssets::Extension)
                    {
                        if (InspectorPanel::s_OpenInputActions)
                            InspectorPanel::s_OpenInputActions(path.string());
                    }
                    else if (ext == PropertyClips::Extension)
                    {
                        // Unity: a double click on an Animation Clip opens the Animation window
                        if (AnimationClipInspector::s_OpenWindow)
                            AnimationClipInspector::s_OpenWindow(path.string());
                    }
                    else if (OpenInExternalEditor(path.string()))
                        return;
                    else if (m_CodeEditorPanel)
                    {
                        m_CodeEditorPanel->OpenFile(path);
                        m_CodeEditorPanel->GetIsOpen() = true;
                    }
                });
            }
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("EditorLayer: Failed to create CodeEditorPanel: {0}", e.what());
        }

        // Link hierarchy selection to inspector
        if (m_HierarchyPanel && m_InspectorPanel)
        {
            m_HierarchyPanel->SetFrameCallback([this](Entity) {
                if (m_ViewportPanel)
                    m_ViewportPanel->FrameSelected();
            });
            m_HierarchyPanel->SetSelectionChangedCallback([this](Entity entity) {
                m_InspectorPanel->SetSelectedEntity(entity);
                if (m_ViewportPanel)
                    m_ViewportPanel->SetSelectedEntity(entity);
                if (m_AnimatorPanel)
                    m_AnimatorPanel->SetSelectedEntity(entity);
                if (m_ShaderEditorPanel)
                    m_ShaderEditorPanel->SetSelectedEntity(entity);

                // Clear the animator selection when an entity is selected
                auto& selInfo = AnimatorPanel::GetSelectionInfo();
                selInfo.HasSelection = false;
                selInfo.IsState = false;
                selInfo.IsTransition = false;
                selInfo.StateName.clear();
                selInfo.TransitionFrom.clear();
                selInfo.TransitionTo.clear();
            });
            
            // Give the scene context to the Inspector
            m_InspectorPanel->SetContext(m_ActiveScene.get());
        }

        CQ_CORE_INFO("EditorLayer: Initialization complete");
        StartupTrace::Mark("editor layer initialized");

        RegisterAutomationCommands();
        SetupAddonHost();

        // Load automatically if a project path came from the command line
        auto& spec = Application::Get().GetSpecification();
        if (spec.CommandLineArgs.Count > 1)
        {
            std::string projectArg = spec.CommandLineArgs[1];
            std::filesystem::path projectPath(projectArg);
            CQ_CORE_INFO("[AutoLoad] Command line project path: {0}", projectPath.string());

            if (std::filesystem::exists(projectPath))
            {
                // Look for a .cqproj file in the folder
                for (auto& entry : std::filesystem::directory_iterator(projectPath))
                {
                    if (entry.path().extension() == ".cqproj")
                    {
                        CQ_CORE_INFO("[AutoLoad] Found cqproj: {0}", entry.path().string());
                        // 270: the loading window while the project opens (like Unity's splash screen); it closes when this block ends
                        // (even on an error)
                        LoadingScreen::Begin(entry.path().stem().string(), projectPath);
                        struct LoadingEnd { ~LoadingEnd() { LoadingScreen::End(); } } loadingEnd;
                        LoadingProgress::Report("Reading project", entry.path().filename().string(), 0.05f);
                        auto loadedProject = std::make_shared<Project>();
                        ProjectSerializer projSerializer(loadedProject);
                        if (projSerializer.Deserialize(entry.path()))
                        {
                            loadedProject->SetProjectDirectory(projectPath);
                            Project::SetActive(loadedProject);
                            // The Content Browser shows the project folder in a project without a start scene
                            // too
                            if (m_ContentBrowserPanel) m_ContentBrowserPanel->RefreshContext();

                            const auto& startScene = loadedProject->GetConfig().StartScene;
                            m_CurrentScenePath = startScene.empty() ? std::filesystem::path() : projectPath / startScene;
                            CQ_CORE_INFO("[AutoLoad] StartScene path: {0}", m_CurrentScenePath.string());

                            if (!m_CurrentScenePath.empty() && std::filesystem::is_regular_file(m_CurrentScenePath))
                            {
                                LoadingProgress::Report("Loading scene", startScene, 0.12f);
                                LoadingProgress::SetRange(0.12f, 0.97f);
                                m_ActiveScene = std::make_shared<Scene>();
                                m_EditorScene = m_ActiveScene;
                                SceneSerializer sceneSerializer(m_ActiveScene);
                                if (m_ViewportPanel)
                                    sceneSerializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
                                if (sceneSerializer.Deserialize(m_CurrentScenePath))
                                {
                                    CQ_CORE_INFO("[AutoLoad] Scene loaded successfully");
                                    StartupTrace::Mark("scene loaded");

                                    if (m_HierarchyPanel) m_HierarchyPanel->SetContext(m_ActiveScene);
                                    if (m_InspectorPanel) m_InspectorPanel->SetContext(m_ActiveScene.get());
                                    if (m_ViewportPanel) m_ViewportPanel->SetContext(m_ActiveScene);
                                    if (m_GamePanel) m_GamePanel->SetContext(m_ActiveScene);
                                    if (m_LightingPanel) m_LightingPanel->SetContext(m_ActiveScene);
                                    if (m_ProjectSettingsPanel) m_ProjectSettingsPanel->SetContext(m_ActiveScene);
                                    if (m_AnimatorPanel) m_AnimatorPanel->SetContext(m_ActiveScene.get());
                                    if (m_ShaderEditorPanel) m_ShaderEditorPanel->SetContext(m_ActiveScene.get());
                                    if (m_AIPanel) m_AIPanel->SetContext(m_ActiveScene);
                                    if (m_ContentBrowserPanel) m_ContentBrowserPanel->RefreshContext();
                                }
                                else
                                {
                                    CQ_CORE_ERROR("[AutoLoad] Failed to deserialize scene");
                                }
                            }
                            else if (!m_CurrentScenePath.empty())
                            {
                                CQ_CORE_ERROR("[AutoLoad] StartScene not found: {0}", m_CurrentScenePath.string());
                                m_CurrentScenePath.clear();
                            }
                        }
                        else
                        {
                            CQ_CORE_ERROR("[AutoLoad] Failed to deserialize cqproj: {0}", entry.path().string());
                        }
                        break;
                    }
                }
            }
            else
            {
                CQ_CORE_ERROR("[AutoLoad] Project path does not exist: {0}", projectPath.string());
            }
        }
    }

    void EditorLayer::OnDetach()
    {
        // If a recording is running it is stopped and waited for while its file is finished in the background (385: finishing
        // no longer stops the main loop)
        Recorder::Stop();
        Recorder::WaitForPendingSave();
        LoadingScreen::Finish();
        UpscalerSelfTest::Cancel();
        UpscalerSelfTest::SetImageReader(nullptr);
        // A clean shutdown: the recovery copy is only for crashes
        if (!m_CurrentScenePath.empty())
            RemoveRecoverySnapshot(m_CurrentScenePath);
        // Remove the log callback before the panels are destroyed (locked; after that the
        // background log thread cannot reach LogPanel)
        Log::SetConsoleCallback(nullptr);
        AI::MCPServer::Get().Stop();
        AI::AIManager::Get().Shutdown();
        // The addon VMs use the shared CQS heap: shut them down before the static destruction order
        AddonHost::Get().UnloadAll();
        // Undo commands may hold a scene (GPU resources): release them while the GL context exists
        UndoRedoManager::Get().Clear();
        // The texture inspector's preview texture (static) is released while the GL context exists
        // too
        AssetInspector::Invalidate();
        // The ImNodes contexts are destroyed by the panels that own them
        DebugDraw::Shutdown();
    }

    void EditorLayer::SyncPanelContexts()
    {
        // Whichever way the active scene changes (loading, a new scene, play / stop, automatic
        // project loading) all panels must see the same scene; otherwise a pointer to a deleted
        // scene stays.
        if (m_ActiveScene.get() != m_PanelSceneContext)
            RefreshAllPanels();
        // A new / opened scene: the undo commands of the old scene are meaningless (and keep the old scene
        // alive)
        if (m_EditorScene.get() != m_UndoSceneOwner)
        {
            if (m_UndoSceneOwner)
                UndoRedoManager::Get().Clear();
            m_UndoSceneOwner = m_EditorScene.get();
        }
    }

    uint64_t EditorLayer::GetSelectedEntityUUID() const
    {
        Entity e = EditorState::Get().GetSelectedEntity();
        Scene* scene = e.GetScene();
        // Only the selection belonging to live scenes is read (do not touch a deleted scene
        // pointer)
        if (!e || !scene || (scene != m_EditorScene.get() && scene != m_RuntimeScene.get()))
            return 0;
        if (!scene->m_Registry.valid(e) || !e.HasComponent<IDComponent>())
            return 0;
        return e.GetComponent<IDComponent>().ID;
    }

    void EditorLayer::RestoreSelectionByUUID(uint64_t uuid)
    {
        Entity found = uuid && m_ActiveScene ? m_ActiveScene->FindEntityByUUID(uuid) : Entity{};
        SelectEntityEverywhere(found);
    }

    // Project Settings > Editor > External Script Editor: open the script in the external editor
    // (false if empty)
    bool EditorLayer::OpenInExternalEditor(const std::string& path)
    {
        const std::string& cmd = ProjectSettings::Editor().ExternalScriptEditor;
        if (cmd.empty())
            return false;
        std::string quoted = "\"";
        for (char c : path)
        {
            if (c == '"' || c == '\\' || c == '$' || c == '`') quoted += '\\';
            quoted += c;
        }
        quoted += "\"";
#ifdef _WIN32
        const std::string line = "start \"\" " + cmd + " " + quoted;
#else
        const std::string line = cmd + " " + quoted + " >/dev/null 2>&1 &";
#endif
        CQ_CORE_INFO("[Editor] Opening {} with {}", path, cmd);
        return RunShell(line.c_str()) == 0;
    }

    void EditorLayer::TrackCreatedEntities()
    {
        // Objects that appear in edit mode without a recorded command (the Create menu, the Insert toolbar, drag and
        // drop, addons, automation) become an undoable "Create" step (in Unity creating an object is undone with Ctrl+Z)
        auto& undo = UndoRedoManager::Get();
        Scene* scene = m_ActiveScene.get();
        if (!scene || !EditorState::Get().IsEditing())
        {
            m_TrackScene = nullptr;
            return;
        }
        auto ids = scene->m_Registry.view<IDComponent>();
        // Objects previewed while dragging into the Viewport do not count until placed (once placed they become a
        // "Create" step)
        const auto& preview = EditorState::Get().GetPlacementPreview();
        size_t count = 0;
        for (auto e : ids)
            if (!preview.count((uint64_t)ids.get<IDComponent>(e).ID))
                ++count;
        auto rebuild = [&]() {
            m_TrackIDs.clear();
            for (auto e : ids)
            {
                const uint64_t id = (uint64_t)ids.get<IDComponent>(e).ID;
                if (!preview.count(id))
                    m_TrackIDs.insert(id);
            }
            m_TrackCount = count;
            m_TrackScene = scene;
            m_TrackVersion = undo.GetVersion();
        };
        if (scene != m_TrackScene || undo.GetVersion() != m_TrackVersion || count < m_TrackCount)
        {
            rebuild();
            return;
        }
        if (count == m_TrackCount)
            return;
        std::vector<uint64_t> created;
        for (auto e : ids)
        {
            const uint64_t id = (uint64_t)ids.get<IDComponent>(e).ID;
            if (!m_TrackIDs.count(id) && !preview.count(id))
                created.push_back(id);
        }
        std::unordered_set<uint64_t> createdSet(created.begin(), created.end());
        std::vector<uint64_t> roots;
        std::string label;
        for (uint64_t id : created)
        {
            Entity e = scene->FindEntityByUUID(id);
            Entity parent = e ? e.GetParent() : Entity{};
            if (e && (!parent || !createdSet.count((uint64_t)parent.GetComponent<IDComponent>().ID)))
            {
                roots.push_back(id);
                if (label.empty())
                    label = "Create " + e.GetComponent<TagComponent>().Tag;
            }
        }
        rebuild();
        if (roots.empty())
            return;
        if (roots.size() > 1)
            label += " (+" + std::to_string(roots.size() - 1) + ")";
        std::shared_ptr<Scene> shared = m_ActiveScene;
        undo.Execute(std::make_shared<CreateEntitiesCommand>(shared, std::move(roots), std::move(created), SceneSnapshotCommand::Capture(shared), label,
                                                             [this]() {
                                                                 SelectEntityEverywhere({});
                                                                 RefreshAllPanels();
                                                             }));
        m_TrackVersion = undo.GetVersion();
    }

    namespace
    {
        // camera_fly automation: the editor camera moves continuously every frame (like RMB + Shift+W: no acceleration,
        // stops at once)
        struct AutomationFly
        {
            glm::vec3 LocalVelocity{ 0.0f };   // x right, y up, z forward (m / s)
            int Frames = 0;
        };
        AutomationFly s_AutomationFly;
        // camera_spin automation: the editor camera turns at a constant speed every frame (around the focal point or in
        // place), then stops at once
        struct AutomationSpin
        {
            glm::vec2 RateDeg{ 0.0f };   // x yaw, y pitch (degrees / s)
            int Frames = 0;
            bool InPlace = false;        // true: the camera turns in place (looking around with a right click), false: around the focal point
        };
        AutomationSpin s_AutomationSpin;
        // place_drag_path automation: while a Create menu entry is dragged into the Viewport (Unreal Place Actors) the cursor advances
        // along a straight path every frame and is released on the last frame. The preview updates every frame as in a real drag (since
        // place_drag + wait were called every other frame, the preview was deleted and recreated at every step)
        struct AutomationPlaceDrag
        {
            std::string Entry;
            glm::vec2 From{ 0.0f }, To{ 0.0f };   // 0..1 in the Viewport
            int Frames = 0, Done = 0;
            bool Hold = false;     // not released at the end of the path: the cursor waits at the last point until the next place_drag_path comes
            bool Active = false;
        };
        AutomationPlaceDrag s_AutomationPlaceDrag;
    }


    void EditorLayer::StartPerformanceReport()
    {
        if (m_PerfReportFramesLeft > 0)
            return;
        using namespace Profiling;
        m_PerfReportWasRecording = FrameProfiler::IsRecording();
        FrameProfiler::Clear();
        FrameProfiler::SetRecording(true);
        m_PerfReportCalls = RendererAPI::GetDriverCalls();
        m_PerfReportRendered = 0;
        m_PerfReportTiming = false;
        m_PerfReportRecordedFrames = 0;
        m_PerfReportFramesLeft = 240;   // frames still to be RENDERED (a minimized window renders none and counts none: the first report had 0 frames)
        m_PerfReportStartTime = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        CQ_CORE_INFO("[Performance] Recording the report ({0} frames) ...", m_PerfReportFramesLeft);
    }

    void EditorLayer::EndPerformanceRecording()
    {
        if (m_PerfReportRecordedFrames > 0)
            return;
        m_PerfReportRecordedFrames = std::max(m_PerfReportRendered, 1);
        m_PerfReportRecorded = RendererAPI::GetDriverCalls();
        Profiling::FrameProfiler::SetRecording(false);
    }

    void EditorLayer::FinishPerformanceReport()
    {
        using namespace Profiling;
        const auto& frames = FrameProfiler::GetFrames();
        EndPerformanceRecording();
        const RendererAPI::DriverCalls timedEnd = RendererAPI::GetDriverCalls();
        const int timedFrames = m_PerfReportTiming ? m_PerfReportRendered - m_PerfReportRecordedFrames : 0;
        m_PerfReportTiming = false;
        RendererAPI::SetDriverCallTiming(false);
        FrameProfiler::SetRecording(m_PerfReportWasRecording);
        std::map<std::string, std::pair<double, int>> gpu;   // name -> (total ms, frames that had it)
        std::map<std::string, std::pair<double, int>> cpu;
        double cpuTotal = 0.0, gpuTotal = 0.0;
        int gpuFrames = 0, usedFrames = 0;
        // The frames whose GPU timestamps resolved; if none did (a driver without timer queries) every frame counts and the GPU rows are empty
        std::map<std::string, double> cpuOwn;
        bool anyGpu = false;
        for (const FrameData& f : frames)
            if (f.GPUMs >= 0.0)
                anyGpu = true;
        double worstCpu = 0.0;
        std::vector<double> cpuTimes, gpuTimes;
        std::map<std::string, std::vector<double>> gpuMs;   // name -> every frame's time: a few stopped frames move an average, not the median
        std::vector<const FrameData*> slowest;
        for (const FrameData& f : frames)
        {
            if (anyGpu && f.GPUMs < 0.0)
                continue;   // the GPU timestamps of the newest frames resolve later
            ++usedFrames;
            slowest.push_back(&f);
            worstCpu = std::max(worstCpu, f.CPUMs);
            cpuTimes.push_back(f.CPUMs);
            cpuTotal += f.CPUMs;
            if (f.GPUMs >= 0.0)
            {
                gpuTotal += f.GPUMs;
                ++gpuFrames;
                gpuTimes.push_back(f.GPUMs);
            }
            std::map<std::string, double> passMs;
            for (const GPUSample& g : f.GPUSamples)
            {
                auto& e = gpu[g.Name];
                e.first += g.DurationMs;
                ++e.second;
                passMs[g.Name] += g.DurationMs;
            }
            for (const auto& [name, ms] : passMs)
                gpuMs[name].push_back(ms);
            // A row's own time (without the rows inside it): time that no row inside explains stays visible
            std::vector<double> own(f.Samples.size());
            for (size_t i = 0; i < f.Samples.size(); ++i)
            {
                own[i] += (double)f.Samples[i].DurationNs * 1e-6;
                if (f.Samples[i].Parent < f.Samples.size())
                    own[f.Samples[i].Parent] -= (double)f.Samples[i].DurationNs * 1e-6;
            }
            for (size_t i = 0; i < f.Samples.size(); ++i)
            {
                const Sample& smp = f.Samples[i];
                const std::string name = std::string(smp.Name) + " [" + FrameProfiler::CategoryName(smp.Cat) + "]";
                auto& e = cpu[name];
                e.first += (double)smp.DurationNs * 1e-6;
                ++e.second;
                cpuOwn[name] += own[i];
            }
        }
        std::filesystem::path dir = Project::GetActive() ? Project::GetActiveProjectDirectory() : std::filesystem::current_path();
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec))
            dir = std::filesystem::current_path();
        const std::filesystem::path path = dir / "PerformanceReport.txt";
        std::ofstream out(path, std::ios::trunc);
        out << "Conqueror's Engine " << CQ_ENGINE_VERSION << " - performance report\n";
        out << "GPU: " << RendererAPI::GetDeviceDescription() << "\n";
        out << "Window: " << (int)m_StartupLastW << "x" << (int)m_StartupLastH;
        if (m_ViewportPanel)
            out << ", Viewport " << (int)m_ViewportPanel->GetViewportSize().x << "x" << (int)m_ViewportPanel->GetViewportSize().y;
        if (m_GamePanel)
            out << ", Game " << (int)m_GamePanel->GetViewportSize().x << "x" << (int)m_GamePanel->GetViewportSize().y;
        out << "\n";
        // On the battery (or with the battery saver) Windows holds the processor and the graphics card down
        if (const std::string power = Platform::GetPowerSource(); !power.empty())
            out << "Power: " << power << "\n";
        out << FasterOf::Report();
        out << "Frames recorded: " << usedFrames << "\n";
        auto median = [](std::vector<double>& v) {
            if (v.empty())
                return 0.0;
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
            return v[v.size() / 2];
        };
        if (usedFrames > 0)
        {
            const double midCpu = median(cpuTimes), midGpu = median(gpuTimes);
            out << "Median CPU frame: " << midCpu << " ms, median GPU: " << midGpu << " ms -> about " << 1000.0 / std::max({ midCpu, midGpu, 0.001 }) << " FPS\n";
            const double avgGpu = gpuFrames > 0 ? gpuTotal / gpuFrames : 0.0;
            out << "Average CPU frame: " << (cpuTotal / usedFrames) << " ms, average GPU: " << avgGpu << " ms -> about " << (1000.0 / std::max(cpuTotal / usedFrames, std::max(avgGpu, 0.001))) << " FPS\n";
            std::sort(cpuTimes.begin(), cpuTimes.end());
            out << "Slowest frame (CPU): " << worstCpu << " ms, 99th percentile: " << cpuTimes[std::min(cpuTimes.size() - 1, (size_t)(cpuTimes.size() * 0.99))] << " ms (60 FPS needs 16.7 ms)\n";
            if (!anyGpu)
                out << "GPU timestamps: not available on this driver (only the CPU rows below)\n";
        }
        if (const RendererAPI::DriverCalls& end = m_PerfReportRecorded; end.Valid)
        {
            auto perFrame = [&](uint64_t a, uint64_t b) { return (double)(a - b) / m_PerfReportRecordedFrames; };
            const RendererAPI::DriverCalls& start = m_PerfReportCalls;
            out << "Per frame: " << perFrame(end.Draws, start.Draws) << " draw calls, " << perFrame(end.StateCalls, start.StateCalls) << " binding calls, "
                << perFrame(end.TargetChanges, start.TargetChanges) << " target changes, " << perFrame(end.BufferWrites, start.BufferWrites) << " buffer writes ("
                << perFrame(end.BufferBytes, start.BufferBytes) / 1024.0 << " KB)\n";
            // The CPU rows below contain these waits: a pass that is first in the frame can show the GPU's time as its own
            if (timedFrames > 0)
            {
                out << "Time in the driver's calls per frame (of it waiting for the GPU):";
                static const char* names[] = { " buffer writes ", ", bindings ", ", draws " };
                for (int k = 0; k < 3; ++k)
                    out << names[k] << (timedEnd.Ms[k] - m_PerfReportTimedStart.Ms[k]) / timedFrames << " ms ("
                        << (timedEnd.WaitMs[k] - m_PerfReportTimedStart.WaitMs[k]) / timedFrames << ")";
                out << " [" << timedFrames << " frames of their own, the measuring itself costs time]\n";
            }
        }
        auto dump = [&](const char* title, std::map<std::string, std::pair<double, int>>& m, int n) {
            std::vector<std::pair<std::string, double>> rows;
            for (auto& [name, v] : m)
                rows.emplace_back(name, v.first / std::max(n, 1));
            std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.second > b.second; });
            out << "\n" << title << " (average ms per frame, largest first)\n";
            for (size_t i = 0; i < rows.size() && i < 40; ++i)
            {
                out << "  " << rows[i].second << "\t" << rows[i].first;
                if (auto it = cpuOwn.find(rows[i].first); &m == &cpu && it != cpuOwn.end() && rows[i].second - it->second / std::max(n, 1) > 0.05)
                    out << "\t(own " << std::max(it->second / std::max(n, 1), 0.0) << ")";
                if (auto it = gpuMs.find(rows[i].first); &m == &gpu && it != gpuMs.end())
                    out << "\t(median " << median(it->second) << ", " << it->second.size() << " frames)";
                out << "\n";
            }
        };
        dump("GPU passes", gpu, usedFrames);
        dump("CPU samples", cpu, usedFrames);
        // What the frames that stood still did
        std::sort(slowest.begin(), slowest.end(), [](const FrameData* a, const FrameData* b) { return a->CPUMs > b->CPUMs; });
        out << "\nSlowest frames (number in the recording: CPU ms, GPU ms; the largest own times)\n";
        for (size_t i = 0; i < slowest.size() && i < 8; ++i)
        {
            const FrameData& f = *slowest[i];
            std::map<std::string, double> own;
            for (const Sample& smp : f.Samples)
            {
                own[smp.Name] += (double)smp.DurationNs * 1e-6;
                if (smp.Parent < f.Samples.size())
                    own[f.Samples[smp.Parent].Name] -= (double)smp.DurationNs * 1e-6;
            }
            std::vector<std::pair<std::string, double>> rows(own.begin(), own.end());
            std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.second > b.second; });
            out << "  " << f.Index - frames.front().Index << ": " << f.CPUMs << ", " << f.GPUMs << ";";
            for (size_t r = 0; r < rows.size() && r < 4; ++r)
                out << " " << rows[r].first << " " << rows[r].second;
            out << "\n";
        }
        out.close();
        CQ_CORE_INFO("[Performance] Report written: {0} ({1} frames)", path.string(), usedFrames);
    }

    namespace
    {
        struct PerfExperiment { const char* Name; const char* Command; };
        // One change at a time from the project's own settings (the console variables of Core/Console/ConsoleVariables.cpp)
        constexpr PerfExperiment kPerfExperiments[] = {
            { "baseline (the project's settings)", "" },
            { "SSAO off", "r.SSAO 0" },
            { "SSAO at half resolution", "r.SSAOFullRes 0" },
            { "SSGI off", "r.SSGI 0" },
            { "SSGI filter in compute groups", "r.SSGIFilterGroups 1" },
            { "SSGI filter as a pixel shader", "r.SSGIFilterGroups 0" },
            { "TAA not by regions", "r.TAARegions 0" },
            { "Short surface programs off", "r.PlainSurfaces 0" },
            { "Bloom off", "r.Bloom 0" },
            { "Shadows off", "r.Shadows 0" },
            { "Volumetric clouds off", "r.VolumetricClouds 0" },
            { "Screen space reflections off", "r.SSR 0" },
            { "Volumetric fog off", "r.VolumetricFog 0" },
            { "Depth of field off", "r.DepthOfField 0" },
            { "Motion blur off", "r.MotionBlur 0" },
            { "Sky atmosphere off", "r.SkyAtmosphere 0" },
            { "Anti-aliasing off", "r.AntiAliasing 0" },
            { "FXAA", "r.AntiAliasing 1" },
            { "TAA", "r.AntiAliasing 3" },
            { "all post-processing off", "r.PostProcess 0" },
        };
        constexpr int kPerfExperimentCount = (int)(sizeof(kPerfExperiments) / sizeof(kPerfExperiments[0]));
        constexpr int kPerfExpWarmFrames = 30, kPerfExpFrames = 90;
    }

    void EditorLayer::StartPerformanceExperiments()
    {
        if (m_PerfExpStep >= 0 || m_PerfReportFramesLeft > 0)
            return;
        using namespace Profiling;
        m_PerfExpWasRecording = FrameProfiler::IsRecording();
        m_PerfExpText.clear();
        m_PerfExpStep = 0;
        m_PerfExpStartTime = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        ConsoleSystem::ClearOverrides();
        {
            std::string out;
            if (kPerfExperiments[0].Command[0])
                ConsoleSystem::Execute(kPerfExperiments[0].Command, out);
        }
        FrameProfiler::Clear();
        FrameProfiler::SetRecording(true);
        m_PerfExpWarmLeft = kPerfExpWarmFrames;
        m_PerfExpFramesLeft = kPerfExpFrames;
        CQ_CORE_INFO("[Performance] Experiments started ({0} steps)", kPerfExperimentCount);
    }

    // Called once per frame from OnUpdate while the experiments run
    void EditorLayer::StepPerformanceExperiments()
    {
        using namespace Profiling;
        if (Application::Get().IsMinimized())
            return;   // a minimized window renders nothing
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (m_PerfExpWarmLeft > 0)
        {
            if (--m_PerfExpWarmLeft == 0)
                FrameProfiler::Clear();   // the frames after the change only
            return;
        }
        --m_PerfExpFramesLeft;
        const bool timeUp = now - m_PerfExpStartTime > 420.0;
        if (m_PerfExpFramesLeft > 0 && !timeUp)
            return;
        // The step is over: its average GPU / CPU time and the slowest passes
        const auto& frames = FrameProfiler::GetFrames();
        // Medians: a frame in which the computer did something else does not count
        std::map<std::string, std::vector<double>> gpu;
        std::vector<double> gpuTimes;
        for (const FrameData& f : frames)
        {
            if (f.GPUMs < 0.0)
                continue;
            gpuTimes.push_back(f.GPUMs);
            std::map<std::string, double> passMs;
            for (const GPUSample& g : f.GPUSamples)
                passMs[g.Name] += g.DurationMs;
            for (const auto& [name, ms] : passMs)
                gpu[name].push_back(ms);
        }
        const int used = (int)gpuTimes.size();
        auto median = [](std::vector<double>& v) {
            if (v.empty())
                return -1.0;
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
            return v[v.size() / 2];
        };
        std::vector<std::pair<std::string, double>> rows;
        for (auto& [name, v] : gpu)
            rows.emplace_back(name, median(v));
        std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.second > b.second; });
        char line[256];
        std::snprintf(line, sizeof(line), "%-38s GPU %8.2f ms  (%d of %d frames)   ", kPerfExperiments[m_PerfExpStep].Name, median(gpuTimes), used, (int)frames.size());
        m_PerfExpText += line;
        for (size_t i = 0; i < rows.size() && i < 10; ++i)
        {
            std::snprintf(line, sizeof(line), "%s %.2f   ", rows[i].first.c_str(), rows[i].second);
            m_PerfExpText += line;
        }
        m_PerfExpText += "\n";

        ++m_PerfExpStep;
        ConsoleSystem::ClearOverrides();
        if (m_PerfExpStep >= kPerfExperimentCount || timeUp)
        {
            FrameProfiler::SetRecording(m_PerfExpWasRecording);
            m_PerfExpStep = -1;
            std::filesystem::path dir = Project::GetActive() ? Project::GetActiveProjectDirectory() : std::filesystem::current_path();
            std::error_code ec;
            if (!std::filesystem::exists(dir, ec))
                dir = std::filesystem::current_path();
            const std::filesystem::path path = dir / "PerformanceExperiments.txt";
            std::ofstream out(path, std::ios::trunc);
            out << "Conqueror's Engine " << CQ_ENGINE_VERSION << " - performance experiments\n";
            out << "GPU: " << RendererAPI::GetDeviceDescription() << "\n";
            out << "Window: " << (int)m_StartupLastW << "x" << (int)m_StartupLastH << "\n";
            out << "Every step: " << kPerfExpWarmFrames << " warm-up frames, then " << kPerfExpFrames << " rendered frames; one setting changed at a time; the ten slowest GPU passes (median ms per frame)\n\n";
            out << m_PerfExpText;
            out.close();
            CQ_CORE_INFO("[Performance] Experiments written: {0}", path.string());
            return;
        }
        {
            std::string out;
            if (kPerfExperiments[m_PerfExpStep].Command[0])
                ConsoleSystem::Execute(kPerfExperiments[m_PerfExpStep].Command, out);
        }
        FrameProfiler::Clear();
        m_PerfExpWarmLeft = kPerfExpWarmFrames;
        m_PerfExpFramesLeft = kPerfExpFrames;
    }

    void EditorLayer::OnUpdate(Timestep ts)
    {
        if (m_PerfExpStep >= 0)
            StepPerformanceExperiments();
        if (m_PerfReportFramesLeft > 0)
        {
            // A minimized window renders nothing: its frames are not counted (the first report had 0 frames); give up after 45 s with what exists
            if (!Application::Get().IsMinimized())
            {
                --m_PerfReportFramesLeft;
                ++m_PerfReportRendered;
            }
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() - m_PerfReportStartTime;
            if (!m_PerfReportTiming && (m_PerfReportFramesLeft <= 0 || seconds > 38.0) && seconds <= 45.0 && m_PerfReportRendered > 0 && RendererAPI::GetDriverCalls().Valid)
            {
                EndPerformanceRecording();
                m_PerfReportTiming = true;
                RendererAPI::SetDriverCallTiming(true);
                m_PerfReportTimedStart = RendererAPI::GetDriverCalls();
                m_PerfReportFramesLeft = kPerfReportTimedFrames;
            }
            else if (m_PerfReportFramesLeft <= 0 || seconds > 45.0)
            {
                m_PerfReportFramesLeft = 0;
                FinishPerformanceReport();
            }
        }
        // Interactive music preview (Inspector): the transitions / the next part are scheduled by the
        // engine clock
        InteractiveMusic::UpdatePreview();
        // No deleted object stays in the selection (a selected object deleted with undo / redo, an object a script deleted): so the
        // panels and Delete do not touch it and crash
        if (EditorState::Get().PruneSelection(m_ActiveScene.get()))
        {
            const std::vector<Entity> keep = EditorState::Get().GetSelectedEntities();
            SelectEntityEverywhere(keep.empty() ? Entity{} : keep.front());
            if (keep.size() > 1)
                EditorState::Get().SelectMultipleEntities(keep);
        }
        // A newly opened scene: the "Bake On Play" navigation mesh is baked into the cache now (on the first frame of the opening,
        // which is slow anyway); no ~70 ms hitch on the first Play
        if (m_EditorScene && m_EditorScene.get() != m_NavPrebakedScene && EditorState::Get().IsEditing())
        {
            m_NavPrebakedScene = m_EditorScene.get();
            CQ_PROFILE_SAMPLE("Navigation.Prebake", AI);
            NavAgents::Prebake(*m_EditorScene);
        }
        if (EditorState::Get().IsPlaying() && m_ActiveScene && Scripting::TestRunner::HasQueuedPlayMode() &&
            Scripting::TestRunner::UpdatePlayMode(*m_ActiveScene, (float)ts))
            OnStopButtonPressed();
        if (s_AutomationFly.Frames > 0 && m_ViewportPanel)
        {
            auto& cam = m_ViewportPanel->GetEditorCamera();
            const glm::vec3 v = s_AutomationFly.LocalVelocity;
            const glm::vec3 world = cam.GetRightDirection() * v.x + cam.GetUpDirection() * v.y + cam.GetForwardDirection() * v.z;
            // A fixed 1/60 s step: in the headless test environment the frame time varies (10-60 FPS); so the motion matches Shift+W
            // at 60 FPS
            cam.SetFocalPoint(cam.GetFocalPoint() + world * (1.0f / 60.0f));
            --s_AutomationFly.Frames;
        }
        if (s_AutomationPlaceDrag.Active && m_ViewportPanel)
        {
            auto& d = s_AutomationPlaceDrag;
            d.Done = std::min(d.Done + 1, d.Frames);
            const float t = (float)d.Done / (float)d.Frames;
            const glm::vec2 uv = d.From + (d.To - d.From) * t;
            const glm::vec2* b = m_ViewportPanel->GetViewportBounds();
            const ImVec2 p(b[0].x + (b[1].x - b[0].x) * uv.x, b[0].y + (b[1].y - b[0].y) * uv.y);
            const bool drop = !d.Hold && d.Done >= d.Frames;
            m_ViewportPanel->UpdatePlacementDrag(d.Entry, p, drop);
            if (drop)
                d = AutomationPlaceDrag{};
        }
        if (s_AutomationSpin.Frames > 0 && m_ViewportPanel)
        {
            auto& cam = m_ViewportPanel->GetEditorCamera();
            const glm::vec3 eye = cam.GetPosition();
            cam.SetYaw(cam.GetYaw() + glm::radians(s_AutomationSpin.RateDeg.x / 60.0f));
            cam.SetPitch(cam.GetPitch() + glm::radians(s_AutomationSpin.RateDeg.y / 60.0f));
            // Turning in place: the focal point moves to the new view direction so that the camera
            // position does not change
            if (s_AutomationSpin.InPlace)
                cam.SetFocalPoint(cam.GetFocalPoint() + (eye - cam.GetPosition()));
            --s_AutomationSpin.Frames;
        }
        SyncPanelContexts();
        TrackCreatedEntities();
        FeedGameInput();
        {
            // A visual script breakpoint: the game pauses at the end of this frame, the graph opens
            // at that node
            std::string graph;
            int node = 0;
            if (Visual::Debugger::ConsumeBreak(graph, node) && EditorState::Get().IsPlaying())
            {
                OnPauseButtonPressed();
                if (m_VisualScriptPanel)
                {
                    const std::string path = Visual::Debugger::GetGraphPath(graph);
                    if (!path.empty() && m_VisualScriptPanel->GetPath() != std::filesystem::path(path))
                        m_VisualScriptPanel->Open(path);
                    m_VisualScriptPanel->ShowBreakpointHit(node);
                }
                CQ_CORE_WARN("[Visual Script] Breakpoint hit in {0} (node {1}): play paused", graph, node);
            }
        }
        // The unsaved change baseline: taken a few frames after the scene or its path changes (opening, a new
        // project)
        if (m_EditorScene.get() != m_BaselineScene || m_CurrentScenePath != m_BaselinePath)
        {
            m_BaselineScene = m_EditorScene.get();
            m_BaselinePath = m_CurrentScenePath;
            m_SceneBaseline.clear();
            m_SceneBaselineDelay = 3;
        }
        if (m_SceneBaselineDelay > 0 && --m_SceneBaselineDelay == 0)
            CaptureSceneBaseline();
        // Project Settings > Editor > Auto Save: save a saved and changed scene at a set interval
        if (const int minutes = ProjectSettings::Editor().AutoSaveMinutes; minutes > 0 && EditorState::Get().IsEditing() && !Automation::IsActive())
        {
            m_SceneAutoSaveTimer += ts.GetSeconds();
            if (m_SceneAutoSaveTimer >= (float)minutes * 60.0f)
            {
                m_SceneAutoSaveTimer = 0.0f;
                if (!m_CurrentScenePath.empty() && HasUnsavedChanges())
                {
                    SaveScene();
                    CQ_CORE_INFO("[Editor] Auto-saved {}", m_CurrentScenePath.string());
                }
            }
        }
        // When the game pauses the sound stops too (as in Unity); on resume it continues where it
        // left off
        if (AudioEngine::IsInitialized())
        {
            AudioEngine::Get().SetPaused(EditorState::Get().IsPaused());
            // A paused scene does not update the audio system: let the mixer meters fade anyway
            if (EditorState::Get().IsPaused())
                AudioMixer::Get().Update();
        }
        {
            CQ_PROFILE_SAMPLE("Addons.Update", Editor);
            AddonHost::Get().Update(ts.GetSeconds());
        }
        if (Profiling::FrameProfiler::IsRecording())
        {
            using Profiling::Counter;
            if (m_ActiveScene)
                Profiling::FrameProfiler::SetCounter(Counter::Entities, (double)m_ActiveScene->m_Registry.view<IDComponent>().size());
            Profiling::FrameProfiler::SetCounter(Counter::ScriptObjects, (double)CQS::CQSHeap::Get().GetObjectCount());
        }
        if (m_PendingPrefabRevert)
        {
            Entity target = m_PendingPrefabRevert;
            m_PendingPrefabRevert = {};
            if (m_ActiveScene && target.GetScene() == m_ActiveScene.get() && m_ActiveScene->m_Registry.valid((entt::entity)target))
            {
                SelectEntityEverywhere({});
                if (Entity fresh = PrefabSerializer::RevertInstance(target))
                    SelectEntityEverywhere(fresh);
            }
        }
        AI::AIManager::Get().Update();
        // The tool calls of external agents (MCP) run on the main thread, in the active scene
        AI::MCPServer::Get().Pump(m_ActiveScene.get());

        auto& editorState = EditorState::Get();

        // Recompile if the shader files changed on disk (a check every second)
        Renderer3D::CheckShaderHotReload();
        // Images changed / deleted on disk (Unity / Unreal reimport): since the scene, the Sprite Renderer and the
        // thumbnails use the same texture object, they all update together
        {
            // Every file twice a second, spread over the frames: all of them in one frame (96 questions to the file system in the FPS template)
            // made that frame 2 ms longer under Wine
            constexpr int kSlices = 25;
            static auto s_LastSlice = std::chrono::steady_clock::now();
            static int s_Slice = 0;
            const auto now = std::chrono::steady_clock::now();
            int due = (int)std::min<long long>((now - s_LastSlice) / std::chrono::milliseconds(500 / kSlices), kSlices);
            if (due > 0)
                s_LastSlice = due == kSlices ? now : s_LastSlice + std::chrono::milliseconds(500 / kSlices) * due;
            for (; due > 0; --due)
            {
                Texture2D::CheckFileChanges(s_Slice, kSlices);
                MaterialAsset::CheckFileChanges(s_Slice, kSlices);   // If a .cqmat changed outside, refresh it in place
                s_Slice = (s_Slice + 1) % kSlices;
            }
        }
        // Edited material assets: to disk when the drag ends
        MaterialEditorUI::FlushPendingSaves();

        // The Log panel's "Error Pause": pause if an error comes while playing
        if (m_LogPanel && m_LogPanel->ConsumeErrorPauseRequest() && editorState.IsPlaying())
            OnPauseButtonPressed();

        // The game's cursor lock (as in Unity / Unreal): while playing the cursor is hidden and locked. Esc, Shift+F1 or
        // losing the window focus releases the lock, and the cursor appears in the middle of the Game view; while
        // released the game does not see the mouse. Clicking the Game view with any mouse button brings the lock back
        // (that click does not go to the game: the weapon does not fire).
        if (editorState.IsPaused())
        {
            // Pausing releases the cursor but the game's request stays: on resume clicking the Game view locks
            // it
            if (Input::GetAppliedCursorMode() != 0)
                Input::ReleaseCursor();
        }
        else if (!editorState.IsPlaying())
        {
            if (Input::GetAppliedCursorMode() != 0 || Input::IsCursorReleased())
                Input::SetCursorMode(0);
        }
        else if (Input::GetCursorMode() != 0)
        {
            // Focus: only at the moment it is lost while focused (Alt+Tab); in a headless / unfocused window
            // the lock may stay
            const bool focused = m_FocusOverride >= 0 ? m_FocusOverride == 1
                                                      : glfwGetWindowAttrib(static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow()), GLFW_FOCUSED) != 0;
            const bool lostFocus = m_WindowWasFocused && !focused;
            m_WindowWasFocused = focused;
            const bool release = ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                                 (ImGui::IsKeyPressed(ImGuiKey_F1, false) && ImGui::GetIO().KeyShift) || lostFocus;
            if (Input::GetAppliedCursorMode() != 0 && release)
            {
                // ImGui screen coordinate -> window coordinate (with multiple viewports ImGui uses absolute
                // coordinates)
                glm::vec2 at(-1.0f);
                if (m_GamePanel)
                {
                    const ImVec2 origin = ImGui::GetMainViewport()->Pos;
                    at = m_GamePanel->GetViewportCenter() - glm::vec2(origin.x, origin.y);
                }
                Input::ReleaseCursor(at.x, at.y);
            }
            else if (Input::IsCursorReleased())
            {
                if (m_GamePanel && m_GamePanel->IsViewportHovered() &&
                    (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
                     ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
                {
                    Input::RecaptureCursor();
                    GameInput::ConsumeHeldButtons();
                    m_GamePanel->RequestFocus();
                }
            }
            // The game wants the lock, the user did not release it but the lock is not applied (an unfocused start):
            // lock when the focus comes
            else if (Input::GetAppliedCursorMode() == 0 && focused)
                Input::RecaptureCursor();
        }
        // While the mouse is locked to the game the editor panels do not see the mouse (no selection in
        // the Hierarchy, buttons, gizmos); the game gets the clicks and the keyboard whether or not they
        // are over the Game view
        {
            ImGuiIO& io = ImGui::GetIO();
            const bool captured = editorState.IsPlaying() && Input::GetAppliedCursorMode() != 0;
            if (captured)
                io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
            else
                io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
            m_GameMouseCaptured = captured;
        }
        
        // Compute the FPS
        m_FrameTime = ts.GetMilliseconds();
        m_FPS = 1.0f / ts.GetSeconds();
        
        // Auto save: a recovery copy in edit mode (like Unreal "Autosaves"; it does not touch the scene file,
        // the runtime state in play mode is never saved)
        if (!m_CurrentScenePath.empty() && editorState.IsEditing())
        {
            m_AutoSaveTimer += ts;
            if (m_AutoSaveTimer >= m_AutoSaveInterval)
            {
                m_AutoSaveTimer = 0.0f;
                WriteRecoverySnapshot();
            }
        }
        
        // Set the viewport info in every mode (for the scripts)
        if (m_ViewportPanel && m_ActiveScene)
        {
            m_ActiveScene->SetViewportBounds(m_ViewportPanel->GetViewportBounds()[0], m_ViewportPanel->GetViewportBounds()[1]);
            m_ActiveScene->SetViewportHovered(m_ViewportPanel->IsViewportHovered());
            m_ActiveScene->SetEditorViewProjection(m_ViewportPanel->GetEditorCamera().GetViewProjection());
            m_ActiveScene->SetUseEditorCameraForScripts(true);
        }

        // Update active scene
        // NOTE: the editor scene render happens only from ViewportPanel::OnUpdate (calling
        // OnUpdateEditor here as well drew the scene / shadows twice per frame and broke the
        // stats). In Play mode OnUpdateRuntime is in GamePanel.
        if (editorState.IsSimulating())
        {
            m_ActiveScene->OnUpdateSimulation(ts);
        }

        // Particle preview: in the editor only the selected systems are simulated (as in Unity); if
        // "Realtime" is on in the scene view they all play
        if (m_ActiveScene)
        {
            const bool editing = EditorState::Get().IsEditing();
            const bool realtime = m_ViewportPanel && m_ViewportPanel->GetViewOptions().Realtime;
            auto view = m_ActiveScene->m_Registry.view<ParticleSystemComponent>();
            for (auto e : view)
                view.get<ParticleSystemComponent>(e).EditorPreview = editing && (realtime || EditorState::Get().IsEntitySelected(Entity{ e, m_ActiveScene.get() }));
        }

        // Update viewport
        if (m_ViewportPanel)
        {
            CQ_PROFILE_SAMPLE("SceneView.Render", Editor);
            CQ_PROFILE_GPU("Scene View");
            // The Viewport image shown in the previous frame (ImGui drew that image; before this frame redraws)
            if (m_ViewportDumpLeft > 0)
                DumpViewportFrame();
            StartupTrace::Stage stage("Scene view render");
            m_ViewportPanel->OnUpdate(ts);
        }

        // A pending multiplayer start (after "Host" pressed Play)
        if (m_MultiplayerPanel)
            m_MultiplayerPanel->Update(!EditorState::Get().IsEditing());

        // Update game panel ("Step" advances one frame while paused)
        if (m_GamePanel)
        {
            CQ_PROFILE_SAMPLE("GameView", Other);
            CQ_PROFILE_GPU("Game View");
            bool advance = editorState.IsPlaying() || m_StepFrame;
            m_GamePanel->SetPlaying(!editorState.IsEditing());
            StartupTrace::Stage stage("Game view render");
            m_GamePanel->OnUpdate(m_StepFrame && !editorState.IsPlaying() ? Timestep(1.0f / 60.0f) : ts, advance);
            m_StepFrame = false;
        }
        if (m_UIEditorPanel)
        {
            m_UIEditorPanel->SetContext(m_ActiveScene);
            m_UIEditorPanel->OnRender();
        }

        // Script requests: QuitGame -> Play stops, LoadScene -> an in-game scene change (at the end of
        // the frame)
        if (!editorState.IsEditing())
        {
            if (SceneManager::TakeQuitRequest())
                OnStopButtonPressed();
            else if (SceneManager::HasPendingLoad())
                LoadRuntimeScene(SceneManager::TakePendingLoad());
        }
        else if (SceneManager::HasPendingLoad())
        {
            SceneManager::Reset();
        }
        
        // Update stats
        if (m_StatsPanel)
        {
            m_StatsPanel->SetStats(Renderer::GetStats());
            m_StatsPanel->SetFPS(m_FPS, m_FrameTime);
        }
    }

    void EditorLayer::DockPaletteNextToTerrain()
    {
        auto dockOf = [](const char* name) -> ImGuiID {
            if (ImGuiWindow* w = ImGui::FindWindowByName(name))
                return w->DockId;
            if (ImGuiWindowSettings* ws = ImGui::FindWindowSettingsByID(ImHashStr(name)))
                return ws->DockId;
            return 0;
        };
        const ImGuiID palette = dockOf("###TilePalette");
        const ImGuiID hierarchy = dockOf("Hierarchy");
        ImGuiID terrain = dockOf("###Terrain");
        if (!terrain || !ImGui::DockContextFindNodeByID(GImGui, terrain))
            terrain = m_ToolsDockId;
        if (!terrain || !ImGui::DockContextFindNodeByID(GImGui, terrain) || palette == terrain)
            return;
        if (palette == 0 || palette == hierarchy || !ImGui::DockContextFindNodeByID(GImGui, palette))
            ImGui::DockBuilderDockWindow("###TilePalette", terrain);
    }

    // 306: since the Palette now comes open when the editor opens, it makes two tabs in the same pane as Terrain: the front tab is the
    // Palette in a 2D project (if the Viewport opened in the 2D view), Terrain in a 3D project. Since the default layout is rebuilt a
    // few frames after startup (and on Reset Layout), the choice is made once for every new pane; after that the tab the user clicked
    // stays. Only the selected tab changes, the keyboard focus does not; if the user moved the two panels into separate panes they are
    // not touched
    void EditorLayer::SelectStartupToolTab()
    {
        if (m_StartupToolTabFrames <= 0)
            return;
        --m_StartupToolTabFrames;
        if (!m_ShowTilePalette || !m_ShowTerrain || !m_ViewportPanel)
            return;
        ImGuiWindow* palette = ImGui::FindWindowByName("###TilePalette");
        ImGuiWindow* terrain = ImGui::FindWindowByName("###Terrain");
        if (!palette || !terrain || !palette->DockNode || palette->DockNode != terrain->DockNode || !palette->DockNode->TabBar)
            return;
        ImGuiDockNode* node = palette->DockNode;
        if (node->ID == m_StartupToolTabNodeID)
            return;
        ImGuiWindow* front = m_ViewportPanel->GetEditorCamera().Is2D() ? palette : terrain;
        node->TabBar->NextSelectedTabId = front->TabId;
        m_StartupToolTabNodeID = node->ID;
    }

    void EditorLayer::OnImGuiRender()
    {
        StartupHold::Flag() = !m_StartupSettled && m_StartupLayoutFrame < 0 && m_StartupFrames < 30;
        if (m_TabWatchFrames > 0)
        {
            // The state of the windows submitted in the previous frame (the tab visibility was
            // updated in that frame)
            --m_TabWatchFrames;
            ImGuiWindow* w = ImGui::FindWindowByName(m_TabWatchWindow.c_str());
            ImGuiWindow* wm = ImGui::FindWindowByName((m_TabWatchWindow + " (Maximized)").c_str());
            const bool front = (w && (w->DockIsActive ? w->DockTabIsVisible : w->Active)) || (wm && wm->Active);
            if (!front)
                ++m_TabWatchBad;
        }
        GameInput::CaptureImGuiFrameInput();
        // 259: for how many frames the window size has stayed the same at startup (the layout is
        // set up when the size settles)
        if (!m_StartupSettled)
        {
            const ImVec2 size = ImGui::GetMainViewport()->Size;
            if (size.x == m_StartupLastW && size.y == m_StartupLastH)
                ++m_StartupStableFrames;
            else
            {
                m_StartupStableFrames = 0;
                m_StartupLastW = size.x;
                m_StartupLastH = size.y;
            }
        }
        // 263: when you navigate in the Viewport with the right or middle button (flying, panning) and release the cursor over
        // another panel (Hierarchy, Inspector ...) that panel's context menu does not open: the release belongs to the window where
        // the press started (as in Unity / Unreal)
        {
            ImGuiContext& g = *GImGui;
            ImGuiIO& io = ImGui::GetIO();
            const ImGuiID hovered = g.HoveredWindow && g.HoveredWindow->RootWindow ? g.HoveredWindow->RootWindow->ID : 0;
            for (int b : { (int)ImGuiMouseButton_Right, (int)ImGuiMouseButton_Middle })
            {
                if (io.MouseClicked[b])
                    m_MousePressWindow[b] = hovered;
                if (io.MouseReleased[b] && m_MousePressWindow[b] != 0 && hovered != m_MousePressWindow[b])
                    io.MouseReleased[b] = false;
                if (!io.MouseDown[b])
                    m_MousePressWindow[b] = 0;
            }
        }
        SyncPanelContexts();
        if (!m_PendingFocusWindow.empty())
        {
            // Names shown like "Profiler" may have been opened with a "###Profiler" ID
            std::string name = m_PendingFocusWindow;
            if (!ImGui::FindWindowByName(name.c_str()) && ImGui::FindWindowByName(("###" + name).c_str()))
                name = "###" + name;
            ImGui::SetWindowFocus(name.c_str());
            m_PendingFocusWindow.clear();
        }

        // New Project Popup
        if (m_ShowNewProjectPopup)
        {
            ImGui::OpenPopup("New Project");
            m_ShowNewProjectPopup = false;
        }

        ImGui::SetNextWindowSize(ImVec2(500, 200), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("New Project", NULL, ImGuiWindowFlags_NoResize))
        {
            ImGui::InputText("Project Name", m_NewProjectName, sizeof(m_NewProjectName));
            
            ImGui::InputText("Location", m_NewProjectLocation, sizeof(m_NewProjectLocation));
            ImGui::SameLine();
            if (ImGui::Button("Browse"))
            {
                nfdchar_t* outPath = nullptr;
                if (NFD_PickFolderU8(&outPath, nullptr) == NFD_OKAY)
                {
                    strncpy(m_NewProjectLocation, outPath, sizeof(m_NewProjectLocation) - 1);
                    NFD_FreePathU8(outPath);
                }
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button("Create", ImVec2(120, 0)))
            {
                std::string projName(m_NewProjectName);
                std::string projLoc(m_NewProjectLocation);

                if (!projName.empty() && !projLoc.empty())
                {
                    std::filesystem::path projectPath = std::filesystem::path(projLoc) / projName;
                    
                    std::filesystem::create_directories(projectPath);
                    std::filesystem::create_directories(projectPath / "Assets" / "Scenes");
                    std::filesystem::create_directories(projectPath / "Assets" / "Scripts");
                    std::filesystem::create_directories(projectPath / "Assets" / "Textures");
                    std::filesystem::create_directories(projectPath / "Assets" / "Materials");
                    std::filesystem::create_directories(projectPath / "Assets" / "Models");
                    std::filesystem::create_directories(projectPath / "Assets" / "Audio");
                    std::filesystem::create_directories(projectPath / "Packages");

                    // A new project's scene is an empty scene (the open scene, with the previous project's contents, used to be
                    // written there)
                    std::filesystem::path scenePath = projectPath / "Assets" / "Scenes" / "Scene.cqscene";
                    auto newScene = std::make_shared<Scene>();
                    SceneSerializer sceneSerializer(newScene);
                    sceneSerializer.Serialize(scenePath);

                    auto project = std::make_shared<Project>();
                    project->SetProjectDirectory(projectPath);
                    auto& config = project->GetConfig();
                    config.Name = projName;
                    config.StartScene = "Assets/Scenes/Scene.cqscene";
                    config.AssetDirectory = "Assets";
                    config.ScriptModulePath = "";

                    std::filesystem::path projectFilePath = projectPath / (projName + ".cqproj");
                    ProjectSerializer projectSerializer(project);
                    projectSerializer.Serialize(projectFilePath);

                    // 303: the editor restarts with the new project (switching in the same process carried the old
                    // project's state)
                    CQ_CORE_INFO("New project created at: {0}", projectPath.string());
                    ImGui::CloseCurrentPopup();
                    RequestProjectSwitch(projectPath);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0)))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        UpdatePrefabStage(ImGui::GetIO().DeltaTime);
        {
            CQ_PROFILE_SAMPLE("GUI.DockSpace", Editor);
            SetupDockspace();
        }
        {
            CQ_PROFILE_SAMPLE("GUI.MenuBar", Editor);
            RenderMenuBar();
        }
        {
            CQ_PROFILE_SAMPLE("GUI.Toolbar", Editor);
            RenderToolbar();
        }
        {
            CQ_PROFILE_SAMPLE("GUI.Panels", Editor);   // (own: what no panel's row names)
            RenderPanels();
        }
        HandleKeyboardShortcuts();
        UpdateStartupPresent();
    }

    namespace
    {
        // The 259 test: a small grey copy of the screen at the frame the cover lifts (every 8th
        // pixel)
        std::vector<uint8_t>& StartupRevealSnapshot()
        {
            static auto& v = *new std::vector<uint8_t>();
            return v;
        }
        int& StartupRevealW() { static int w = 0; return w; }
        int& StartupRevealH() { static int h = 0; return h; }
        void SnapshotBackbuffer(uint32_t fbw, uint32_t fbh, std::vector<uint8_t>& out, int& w, int& h)
        {
            std::vector<uint8_t> rgba;
            Automation::ReadBackbufferRegion(0, 0, (int)fbw, (int)fbh, rgba);
            w = (int)fbw / 8;
            h = (int)fbh / 8;
            out.assign((size_t)w * h, 0);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const size_t i = ((size_t)(y * 8) * fbw + (size_t)(x * 8)) * 4;
                    if (i + 2 < rgba.size())
                        out[(size_t)y * w + x] = (uint8_t)((rgba[i] + rgba[i + 1] + rgba[i + 2]) / 3);
                }
        }
    }

    // 259: when the editor opened the layout looked unsettled in the first frames (Stats empty, no tab titles, the bottom panels large).
    // The causes: the window was asked for at 1920x1080, and if the screen / work area was smaller the window manager shrank it after the
    // first frames, and since the layout was set up with the first frame's size the bottom / side panels stayed large; ImGui hides new
    // windows in their first frames to measure their size; Stats wrote no number until the measurement entered the layout. Now: the window
    // opens maximised (EditorApp), the layout is set up when the window size settles (SetupDockspace), and no frame goes to the screen
    // until that frame and the panels' hidden first frames (no cover: the window appears in its settled state the first time), and Stats
    // shows the screen's refresh rate on the first frame. At most 40 frames are waited
    void EditorLayer::UpdateStartupPresent()
    {
        if (m_StartupSettled)
        {
            // The editor's first frame went to the screen: the splash window closes two frames later (so no empty screen
            // shows in between) (270)
            if (m_StartupSplashCloseIn > 0 && --m_StartupSplashCloseIn == 0)
                LoadingScreen::Finish();

            return;
        }
        // The main window starts hidden (only the splash window is visible while the project loads): shown on the first
        // frame; frames do not go to the screen until the layout settles
        if (m_StartupFrames == 0)
        {
            GLFWwindow* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
            // Windows: the native card is on screen, the window (still white, frames are not presented yet) is shown only when the layout has settled
            if (!glfwGetWindowAttrib(window, GLFW_VISIBLE) && !WindowsSplash::IsOpen())
                glfwShowWindow(window);
        }
        ++m_StartupFrames;
        // Every start-up frame (the card waits for them): the trace shows what each one costs together with the shader links / first draws inside it
        StartupTrace::Mark("start-up frame " + std::to_string(m_StartupFrames) + (m_StartupLayoutFrame >= 0 ? ", layout built" : ", layout not built"));
        // (No full-screen dark backdrop behind the card any more (Liste 4): it was the black screen the user saw when the editor opened. The main window is hidden
        // until its first frame is on screen, so nothing white shows around the card.)
        const bool layoutReady = m_StartupLayoutFrame >= 0 && m_StartupFrames - m_StartupLayoutFrame >= 3;
        const bool statsReady = !m_StatsPanel || m_StatsPanel->IsShowingFPS();
        if ((layoutReady && m_StartupStableFrames >= 2 && statsReady) || m_StartupFrames > 40)
        {
            m_StartupSettled = true;
            m_StartupSplashCloseIn = 1;   // the card never stays next to / over the editor window (Liste 4): the window is shown with a rendered frame, the card closes the next frame (Windows too)
            {
                GLFWwindow* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
                if (!glfwGetWindowAttrib(window, GLFW_VISIBLE))
                    Application::Get().GetWindow().Show();   // Windows: applied after this frame's swap
            }
            StartupTrace::Mark("DONE (editor first frame shown)");
            if (!Automation::IsActive())
            {
                // The picture's width from the PNG header (big-endian at byte 16)
                const auto dir = Project::GetActiveProjectDirectory();
                uint32_t pictureWidth = 0;
                if (!dir.empty())
                {
                    std::ifstream png(dir / "Library" / "thumbnail.png", std::ios::binary);
                    unsigned char head[24] = {};
                    if (png.read(reinterpret_cast<char*>(head), 24))
                        pictureWidth = ((uint32_t)head[16] << 24) | ((uint32_t)head[17] << 16) | ((uint32_t)head[18] << 8) | head[19];
                    // The picture on the start card and in the Hub is the project's Library/thumbnail.png; a project made from a template has the template's small
                    // preview (384 x 216) which the card stretched blurry (Liste 1, photo 110): it is renewed at 960 x 540 from the Game view when the game is stopped
                    m_ThumbnailSmall = pictureWidth < 900;
                }
            }
            CQ_CORE_INFO("[Editor] First frame shown after {0} frames (layout built at frame {1}, window {2}x{3})", m_StartupFrames,
                         m_StartupLayoutFrame, (int)m_StartupLastW, (int)m_StartupLastH);
            if (Automation::IsActive())
                Automation::AddFrameCheck("startup reveal snapshot", 1, [](uint32_t fbw, uint32_t fbh, std::string&) {
                    SnapshotBackbuffer(fbw, fbh, StartupRevealSnapshot(), StartupRevealW(), StartupRevealH());
                    return true;
                });
            return;
        }
        ImGuiLayer::RequestSkipPresent();
    }

    void EditorLayer::OnEvent(Event& e)
    {
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<WindowFileDropEvent>([this](WindowFileDropEvent& drop) {
            // Every drop is logged: it tells apart a drop that never reached the editor (the window system) from one that could not
            // be imported
            CQ_CORE_INFO("Dropped on the editor: {0} item(s){1}{2}", drop.GetPaths().size(), drop.GetPaths().empty() ? "" : ", first ",
                         drop.GetPaths().empty() ? std::string() : drop.GetPaths().front());
            if (m_ContentBrowserPanel)
                m_ContentBrowserPanel->QueueDroppedFiles(drop.GetPaths());
            return true;
        });
        if (m_ViewportPanel)
            m_ViewportPanel->OnEvent(e);
    }

    namespace
    {
        // The toolbar's widths (defined with the ribbon below): the default layout leaves room for them
        float HomeRibbonWidth();
        float PlayGroupWidth();
    }

    void EditorLayer::SetupDockspace()
    {
        static bool dockspaceOpen = true;
        static bool opt_fullscreen_persistant = true;
        bool opt_fullscreen = opt_fullscreen_persistant;
        static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;

        ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
        if (opt_fullscreen)
        {
            ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->Pos);
            ImGui::SetNextWindowSize(viewport->Size);
            ImGui::SetNextWindowViewport(viewport->ID);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
            window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
        }

        // The window is cleared with its background colour, no rectangle over the whole screen (every one of them costs a slow graphics card with shared
        // memory about as much as copying the finished image; the views leave out theirs too: SkipPanelBackground)
        if (opt_fullscreen)
            ImGuiLayer::ClearThisFrame(ImGuiCol_WindowBg);
        if (opt_fullscreen || (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode))
            window_flags |= ImGuiWindowFlags_NoBackground;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("DockSpace", &dockspaceOpen, window_flags);
        ImGui::PopStyleVar();

        if (opt_fullscreen)
            ImGui::PopStyleVar(2);

        // DockSpace
        ImGuiIO& io = ImGui::GetIO();
        ImGuiStyle& style = ImGui::GetStyle();
        float minWinSizeX = style.WindowMinSize.x;
        style.WindowMinSize.x = 370.0f;
        
        if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)
        {
            ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
            ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);

            static auto first_time = true;
            // The first setup when the window size stays fixed for two frames (when maximising / the window manager's shrinking ends);
            // at the 30th frame at the latest
            const bool sizeSettled = m_StartupSettled || m_StartupStableFrames >= 2 || m_StartupFrames >= 30;
            if ((first_time && sizeSettled) || m_ResetLayout)
            {
                if (first_time)
                    m_StartupLayoutFrame = m_StartupFrames;
                if (m_ResetLayout)
                    m_PendingFocusWindow = "Viewport";   // in the default layout the Viewport tab is in front (Game behind it)
                // 306: in a newly set up Terrain / Palette pane the front tab is chosen again (the Palette in a 2D project,
                // Terrain in 3D)
                m_StartupToolTabNodeID = 0;
                m_StartupToolTabFrames = 120;
                // 372: in a 2D project's default layout the Lighting window does not come open (3D light / sky / shadow settings; it is
                // not open in Unity's 2D template either). It can always be opened from the menu or the ribbon; in 3D projects it keeps
                // coming open
                if ((m_ViewportPanel && m_ViewportPanel->GetEditorCamera().Is2D()) || ProjectSettings::Editor().DefaultBehaviorMode == 1)
                    m_ShowLighting = false;
                first_time = false;
                m_ResetLayout = false;

                ImGui::DockBuilderRemoveNode(dockspace_id);
                ImGui::DockBuilderAddNode(dockspace_id, dockspace_flags | ImGuiDockNodeFlags_DockSpace);
                ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->Size);

                // Split off the right side first (Inspector, Lighting, etc.)
                // A quarter of the window, but at 1920 that left the toolbar 30 px too narrow for its last button (Save): the Inspector gives up what the
                // HOME tab needs, down to 340 px (its fields are laid out for that width; a small window already had it)
                const float layoutWidth = std::max(ImGui::GetMainViewport()->Size.x, 1.0f);
                // CQ_TOOLBAR_WIDTH=<pixels> (tests): this number instead, so that a test measures the same part of the picture whatever the toolbar's buttons need
                const char* fixedToolbar = std::getenv("CQ_TOOLBAR_WIDTH");
                const float fixedWidth = fixedToolbar ? (float)std::atof(fixedToolbar) : 0.0f;
                const float toolbarNeeds = fixedWidth > 0.0f ? fixedWidth : HomeRibbonWidth() + PlayGroupWidth() + 22.0f;   // + the toolbar's side margins, the splitter and 8 pixels before Play
                const float rightWidth = std::min(layoutWidth * 0.25f, std::max(340.0f, layoutWidth - toolbarNeeds));
                auto dock_id_right = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Right, rightWidth / layoutWidth, nullptr, &dockspace_id);
                
                // Split off the bottom (Content Browser, Console)
                auto dock_id_down = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Down, 0.25f, nullptr, &dockspace_id);
                
                // Split off an area at the very top for the toolbar (above the Hierarchy +
                // Viewport)
                auto dock_id_top = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Up, 106.0f / std::max(ImGui::GetMainViewport()->Size.y * 0.75f, 400.0f), nullptr, &dockspace_id);
                
                // Split off the left side (Hierarchy) and the Terrain tools below it
                auto dock_id_left = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Left, 0.28f, nullptr, &dockspace_id);
                auto dock_id_left_bottom = ImGui::DockBuilderSplitNode(dock_id_left, ImGuiDir_Down, 0.42f, nullptr, &dock_id_left);
                m_ToolsDockId = dock_id_left_bottom;

                // Add the NoTabBar flag to the toolbar dock node
                ImGuiDockNode* toolbar_node = ImGui::DockBuilderGetNode(dock_id_top);
                if (toolbar_node)
                    toolbar_node->LocalFlags |= ImGuiDockNodeFlags_NoTabBar;

                // Dock windows
                ImGui::DockBuilderDockWindow("##toolbar", dock_id_top);
                ImGui::DockBuilderDockWindow("Hierarchy", dock_id_left);
                ImGui::DockBuilderDockWindow("Inspector", dock_id_right);
                ImGui::DockBuilderDockWindow("Lighting", dock_id_right);
                ImGui::DockBuilderDockWindow("Project Settings", dock_id_right);
                ImGui::DockBuilderDockWindow("###Multiplayer", dock_id_right);
                ImGui::DockBuilderDockWindow("AI Assistant", dock_id_right);
                // Unity: the Navigation and Occlusion Culling windows open as tabs next to the Inspector (opened without a layout
                // they became a narrow vertical strip sized to the wrapped text and covered the Viewport and the Content Browser)
                ImGui::DockBuilderDockWindow("Navigation", dock_id_right);
                ImGui::DockBuilderDockWindow("###OcclusionCulling", dock_id_right);
                ImGui::DockBuilderDockWindow("Content Browser", dock_id_down);
                ImGui::DockBuilderDockWindow("Log", dock_id_down);
                ImGui::DockBuilderDockWindow("Console", dock_id_down);
                ImGui::DockBuilderDockWindow("###Timeline", dock_id_down);
                ImGui::DockBuilderDockWindow("###AnimationWindow", dock_id_down);   // Unity: Animation in the bottom pane (next to Project / Console)
                ImGui::DockBuilderDockWindow("Viewport", dockspace_id);
                ImGui::DockBuilderDockWindow("Game", dockspace_id);
                ImGui::DockBuilderDockWindow("###UI Editor", dockspace_id);
                ImGui::DockBuilderDockWindow("Animator", dockspace_id);
                ImGui::DockBuilderDockWindow("###Terrain", dock_id_left_bottom);
                // 282: the Palette as a tab next to Terrain (the tool panels pane); 199: Bind Widgets next to the Hierarchy (opens
                // when the UI Editor opens, closes when it closes)
                ImGui::DockBuilderDockWindow("###TilePalette", dock_id_left_bottom);
                ImGui::DockBuilderDockWindow("###BindWidgets", dock_id_left);
                ImGui::DockBuilderDockWindow("###Audio Mixer", dockspace_id);
                ImGui::DockBuilderDockWindow("###Sprite Editor", dockspace_id);
                ImGui::DockBuilderDockWindow("Shader Graph Editor", dockspace_id);
                ImGui::DockBuilderDockWindow("Code Editor###CodeEditor", dockspace_id);
                ImGui::DockBuilderDockWindow("###VisualScript", dockspace_id);
                ImGui::DockBuilderDockWindow("###NodeAsset", dockspace_id);

                ImGui::DockBuilderFinish(dockspace_id);
            }

            // 247: if a panel was dropped as a tab onto the ribbon (into the toolbar's pane, which has no tab bar: the panel vanishes)
            // or came that way from an old layout file, it is moved back to the main area. The toolbar's window class blocks new drops
            if (ImGuiDockNode* central = ImGui::DockBuilderGetCentralNode(ImGui::GetID("MyDockSpace")))
                m_CentralDockId = central->ID;
            if (m_ToolbarDockId && m_CentralDockId)
                for (ImGuiWindow* w : GImGui->Windows)
                    if (w->DockId == m_ToolbarDockId && std::strcmp(w->Name, "##toolbar") != 0 && !(w->Flags & ImGuiWindowFlags_ChildWindow && !w->DockIsActive))
                    {
                        CQ_CORE_WARN("[Editor] '{0}' was docked into the toolbar: moved back to the main area", w->Name);
                        ImGui::DockBuilderDockWindow(w->Name, m_CentralDockId);
                        m_PendingFocusWindow = w->Name;   // the returning panel's tab to the front (so it does not stay behind another tab)
                    }
        }

        style.WindowMinSize.x = minWinSizeX;
    }

    void EditorLayer::RenderMenuBar()
    {
        if (ImGui::BeginMenuBar())
        {
            FileMenu();
            EditMenu();
            GameObjectMenu();
            WindowMenu();
            AddonsMenu();
            // 373: Help at the very end (as in Unity, Unreal, Godot and desktop applications)
            BuildMenu();
            DebugMenu();
            HelpMenu();
            SelfTestReportWindow();

            float buttonWidth = 50.0f;
            // The bug in the Unity status bar: visible while Debug Mode is on, clicking it returns
            // to Release
            if (Scripting::ScriptDebugMode())
            {
                const float debugWidth = ImGui::CalcTextSize(ICON_FA_BUG "  Debug Mode").x + 16.0f;
                ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - buttonWidth - debugWidth - 20.0f));
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.45f, 0.10f, 0.9f));
                if (ImGui::Button(ICON_FA_BUG "  Debug Mode"))
                {
                    Scripting::ScriptDebugMode() = false;
                    SaveScriptDebugSetting();
                }
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                    ImGui::SetTooltip("Scripts compile without optimization and with debug info (attach a debugger to step through them).\nClick to switch to Release Mode.");
            }
            float rightX = ImGui::GetWindowWidth() - buttonWidth - 10.0f;
            if (rightX > ImGui::GetCursorPosX())
            {
                ImGui::SameLine(rightX);
            }
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.8f, 0.9f));
            if (ImGui::Button(" AI ", ImVec2(buttonWidth, 0)))
            {
                m_ShowAIPanel = !m_ShowAIPanel;
            }
            ImGui::PopStyleColor();

            ImGui::EndMenuBar();
        }
    }

    namespace
    {
        // The ribbon's automatic button widths. When a tab's groups are wider than the toolbar (a small window, a wide Inspector), its buttons lose their side
        // margins, only as much as needed; where that is not enough (a 1366 pixel laptop screen) whole groups turn into two rows of small icons, one group
        // after the other (Office's ribbon does the same). The last buttons used to be cut off
        constexpr float kStackedButton = 26.0f, kRibbonGap = 2.0f;
        struct RibbonGroupWidth
        {
            float Full = 0.0f, Compact = 0.0f;   // the sum of its automatic buttons at full size and as narrow as the labels allow
            int Buttons = 0;
            int StackOrder = 0;                  // 1, 2, ...: the order in which the groups are stacked; 0: never
            float StackedWidth() const { const int columns = (Buttons + 1) / 2; return columns * kStackedButton + (columns - 1) * kRibbonGap; }
            float FullWidth() const { return Full + (Buttons - 1) * kRibbonGap; }
        };
        struct RibbonWidths
        {
            float Squeeze = 0.0f;                // 0: full size, 1: as narrow as the labels allow
            int StackUpTo = 0;                   // the groups with a StackOrder up to this one are stacked
            float Saved = 0.0f;                  // how much narrower than at full size the groups drawn since the last reset are
            std::vector<RibbonGroupWidth> Groups;
            bool InGroup = false, Stacked = false;
            ImVec2 StackOrigin{ 0.0f, 0.0f };
        };
        RibbonWidths s_Ribbon;

        float RibbonButtonWidth(const char* label)
        {
            return std::max(44.0f, ImGui::GetFont()->CalcTextSizeA(12.0f, FLT_MAX, 0.0f, label).x + 14.0f);
        }

        // Ribbon button: an icon on top, a label below (Roblox Studio / Office style)
        // id: a fixed ID if the label changes (like the recording time); otherwise the click is lost between
        // press and release
        bool RibbonButton(const char* icon, const char* label, const char* tooltip, bool active = false, float width = 0.0f, bool enabled = true,
                          const char* id = nullptr)
        {
            ImFont* font = ImGui::GetFont();
            const float labelSize = 12.0f;
            float lw = font->CalcTextSizeA(labelSize, FLT_MAX, 0.0f, label).x;
            float w = width;
            const bool stacked = w <= 0.0f && s_Ribbon.InGroup && s_Ribbon.Stacked;
            if (w <= 0.0f && s_Ribbon.InGroup)
            {
                RibbonGroupWidth& group = s_Ribbon.Groups.back();
                const float full = RibbonButtonWidth(label), compact = std::min(full, std::max(32.0f, std::ceil(lw) + 6.0f));
                group.Full += full;
                group.Compact += compact;
                if (stacked)
                {
                    w = kStackedButton;
                    ImGui::SetCursorScreenPos(ImVec2(s_Ribbon.StackOrigin.x + (group.Buttons / 2) * (kStackedButton + kRibbonGap),
                                                     s_Ribbon.StackOrigin.y + (group.Buttons % 2) * (kStackedButton + kRibbonGap)));
                }
                else
                {
                    w = std::floor(full + (compact - full) * s_Ribbon.Squeeze);
                    s_Ribbon.Saved += full - w;
                }
                ++group.Buttons;
            }
            else if (w <= 0.0f)
                w = RibbonButtonWidth(label);
            const float h = stacked ? kStackedButton : 54.0f;
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(id ? id : icon);
            ImGui::BeginDisabled(!enabled);
            bool pressed = ImGui::InvisibleButton(id ? "##ribbon" : label, ImVec2(w, h));
            bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
            ImGui::EndDisabled();
            ImGui::PopID();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (active)
                dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(ImVec4(0.26f, 0.59f, 0.98f, held ? 0.55f : 0.38f)), 5.0f);
            else if (hovered && enabled)
                dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(ImVec4(1, 1, 1, held ? 0.14f : 0.08f)), 5.0f);
            ImU32 col = ImGui::GetColorU32(enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled);
            const float iconSize = stacked ? 15.0f : 19.0f;
            ImVec2 is = font->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, icon);
            dl->AddText(font, iconSize, ImVec2(p.x + (w - is.x) * 0.5f, stacked ? p.y + (h - is.y) * 0.5f : p.y + 7.0f), active ? ImGui::GetColorU32(ImVec4(0.55f, 0.78f, 1.0f, 1.0f)) : col, icon);
            if (!stacked)
                dl->AddText(font, labelSize, ImVec2(p.x + (w - lw) * 0.5f, p.y + h - labelSize - 7.0f), col, label);
            if (hovered && ((tooltip && tooltip[0]) || stacked))
                ImGui::SetTooltip("%s", tooltip && tooltip[0] ? tooltip : label);
            return pressed && enabled;
        }

        struct RibbonGroup
        {
            float StartX = 0.0f;
            const char* Caption = "";
        };

        // stackOrder: which group turns into two rows of small icons first when the toolbar is too narrow (1 first; 0 never)
        RibbonGroup BeginRibbonGroup(const char* caption, int stackOrder = 0)
        {
            RibbonGroup g;
            s_Ribbon.Groups.push_back({});
            s_Ribbon.Groups.back().StackOrder = stackOrder;
            s_Ribbon.InGroup = true;
            s_Ribbon.Stacked = stackOrder > 0 && stackOrder <= s_Ribbon.StackUpTo;
            s_Ribbon.StackOrigin = ImGui::GetCursorScreenPos();
            g.StartX = ImGui::GetCursorScreenPos().x;
            g.Caption = caption;
            ImGui::BeginGroup();
            return g;
        }

        void EndRibbonGroup(const RibbonGroup& g, float top)
        {
            if (s_Ribbon.Stacked && s_Ribbon.Groups.back().Buttons > 0)
                s_Ribbon.Saved += s_Ribbon.Groups.back().FullWidth() - s_Ribbon.Groups.back().StackedWidth();
            s_Ribbon.InGroup = s_Ribbon.Stacked = false;
            ImGui::EndGroup();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float endX = ImGui::GetItemRectMax().x;
            ImFont* font = ImGui::GetFont();
            const float cs = 11.0f;
            float cw = font->CalcTextSizeA(cs, FLT_MAX, 0.0f, g.Caption).x;
            dl->AddText(font, cs, ImVec2(g.StartX + (endX - g.StartX - cw) * 0.5f, top + 57.0f), ImGui::GetColorU32(ImGuiCol_TextDisabled), g.Caption);
            ImGui::SameLine(0.0f, 7.0f);
            ImVec2 p = ImGui::GetCursorScreenPos();
            dl->AddLine(ImVec2(p.x - 4.0f, top + 4.0f), ImVec2(p.x - 4.0f, top + 68.0f), ImGui::GetColorU32(ImGuiCol_Separator));
            ImGui::SameLine(0.0f, 5.0f);
        }

        // The width the HOME tab needs with full-size buttons (the default layout gives the toolbar this much room, so that its last button, Save,
        // is not cut off). The labels are the ones drawn in RenderToolbar; the test ribbon_save_visible fails if the two drift apart
        float HomeRibbonWidth()
        {
            const std::initializer_list<const char*> groups[] = {
                { "Paste", "Copy", "Cut", "Duplicate" }, { "Select", "Move", "Rotate", "Scale", "Rect", "Transform" }, { "Snap", "Collide" },
                { "Insert", "Shape", "Light", "Terrain" }, { "Focus", "Delete", "Undo", "Redo" }, { "New", "Open", "Save" } };
            float w = 0.0f;
            for (const auto& group : groups)
            {
                for (const char* label : group)
                    w += RibbonButtonWidth(label);
                w += (float)(group.size() - 1) * 2.0f + 5.0f;   // the gaps between the buttons and the one with the separator (EndRibbonGroup)
            }
            return w + 52.0f + 2.0f + 2.0f + std::max(64.0f, ImGui::CalcTextSize(" Snap step").x);   // Local / Global and the snap step field
        }

        // Play, Pause, Step (46 each), Record 52, the recording settings arrow, the gaps and the separator's margin
        float PlayGroupWidth()
        {
            const float recCaretW = std::max(20.0f, ImGui::CalcTextSize(ICON_FA_CARET_DOWN).x + 12.0f);
            return 3 * 46.0f + 52.0f + recCaretW + 3 * 2.0f + 8.0f + 4.0f;
        }
    }

    void EditorLayer::RenderToolbar()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 2.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 0.0f));
        // 247: no other panel can be added to the ribbon pane as a tab, it cannot be split, and the ribbon cannot be undocked (dragging
        // the Viewport onto the top bar made it vanish: since the pane has no tab bar only the ribbon was visible)
        {
            ImGuiWindowClass toolbarClass;
            toolbarClass.DockNodeFlagsOverrideSet = (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoTabBar | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoDockingSplit | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoUndocking
                                                  | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoWindowMenuButton | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoCloseButton
                                                  | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoDockingOverMe | (ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoDockingOverOther;
            ImGui::SetNextWindowClass(&toolbarClass);
        }
        ImGui::Begin("##toolbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoMove);
        m_ToolbarDockId = ImGui::GetWindowDockID();

        auto& editorState = EditorState::Get();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // ---- Tab strip
        static const char* tabs[] = { "HOME", "CREATE", "PLAY", "VIEW", "ADDONS" };
        {
            ImVec2 p0 = ImGui::GetCursorScreenPos();
            for (int i = 0; i < 5; ++i)
            {
                if (i > 0) ImGui::SameLine(0.0f, 2.0f);
                bool active = m_RibbonTab == i;
                ImVec2 ts = ImGui::CalcTextSize(tabs[i]);
                ImVec2 p = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton(tabs[i], ImVec2(ts.x + 26.0f, 22.0f)))
                    m_RibbonTab = i;
                bool hovered = ImGui::IsItemHovered();
                if (active)
                {
                    dl->AddRectFilled(p, ImVec2(p.x + ts.x + 26.0f, p.y + 22.0f), ImGui::GetColorU32(ImGuiCol_TabSelected), 4.0f, ImDrawFlags_RoundCornersTop);
                    dl->AddLine(ImVec2(p.x + 4, p.y + 21.0f), ImVec2(p.x + ts.x + 22.0f, p.y + 21.0f), ImGui::GetColorU32(UI::Colors::Accent), 2.0f);
                }
                else if (hovered)
                    dl->AddRectFilled(p, ImVec2(p.x + ts.x + 26.0f, p.y + 22.0f), ImGui::GetColorU32(ImVec4(1, 1, 1, 0.06f)), 4.0f, ImDrawFlags_RoundCornersTop);
                dl->AddText(ImVec2(p.x + 13.0f, p.y + (22.0f - ts.y) * 0.5f), ImGui::GetColorU32(active ? ImGuiCol_Text : ImGuiCol_TextDisabled), tabs[i]);
            }
            // Right: the scene name
            std::string sceneName = m_PrefabStage.Active ? m_PrefabStage.Path.stem().string() + " (Prefab)"
                                  : m_CurrentScenePath.empty() ? std::string("Untitled") : m_CurrentScenePath.stem().string();
            ImVec2 ns = ImGui::CalcTextSize(sceneName.c_str());
            dl->AddText(ImVec2(p0.x + ImGui::GetContentRegionAvail().x - ns.x - 8.0f, p0.y + 4.0f), ImGui::GetColorU32(ImGuiCol_TextDisabled), sceneName.c_str());
            dl->AddLine(ImVec2(p0.x - 6.0f, p0.y + 22.0f), ImVec2(p0.x + ImGui::GetWindowWidth(), p0.y + 22.0f), ImGui::GetColorU32(ImGuiCol_Separator));
        }

        // ---- Ribbon contents
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + 3.0f));
        const float top = ImGui::GetCursorScreenPos().y;
        // The real width of the play group on the right: a fixed 270 px used to be reserved, ~50 px stayed empty to the right of the arrow, and the groups in
        // the left ribbon did not fit
        const float playGroupW = PlayGroupWidth();
        const int gizmo = m_ViewportPanel ? m_ViewportPanel->GetGizmoType() : 7;
        auto setGizmo = [&](int t) { if (m_ViewportPanel) m_ViewportPanel->SetGizmoType(t); };
        Entity selected = editorState.GetSelectedEntity();

        auto toolsGroup = [&]() {
            auto g = BeginRibbonGroup("Tools", 3);
            if (RibbonButton(ICON_FA_ARROW_POINTER, "Select", "Select / view tool (Q or Ctrl+1)", gizmo == -1)) setGizmo(-1);
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_UP_DOWN_LEFT_RIGHT, "Move", "Move (W or Ctrl+2)", gizmo == ImGuizmo::TRANSLATE)) setGizmo(ImGuizmo::TRANSLATE);
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_ROTATE, "Rotate", "Rotate (E or Ctrl+4)", gizmo == ImGuizmo::ROTATE)) setGizmo(ImGuizmo::ROTATE);
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_UP_RIGHT_AND_DOWN_LEFT_FROM_CENTER, "Scale", "Scale (R or Ctrl+3)", gizmo == ImGuizmo::SCALE)) setGizmo(ImGuizmo::SCALE);
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_VECTOR_SQUARE, "Rect", "Rect tool (T): drag a 2D object to move it, drag its handles to resize it", gizmo == ViewportPanel::kGizmoRect)) setGizmo(ViewportPanel::kGizmoRect);
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_CUBES, "Transform", "Universal transform (Y)", gizmo == ImGuizmo::UNIVERSAL)) setGizmo(ImGuizmo::UNIVERSAL);
            EndRibbonGroup(g, top);
        };
        auto snapGroup = [&]() {
            auto g = BeginRibbonGroup("Snap & Space");
            bool world = editorState.GetGizmoMode() == GizmoMode::World;
            if (RibbonButton(world ? ICON_FA_GLOBE : ICON_FA_CUBE, world ? "Global" : "Local", "Gizmo orientation (X)", false, 52.0f))
                editorState.ToggleGizmoMode();
            ImGui::SameLine();
            bool snap = editorState.IsSnapEnabled();
            if (RibbonButton(ICON_FA_MAGNET, "Snap", "Grid snapping (hold Ctrl to toggle while dragging)", snap))
                editorState.SetSnapEnabled(!snap);
            ImGui::SameLine();
            bool collisions = editorState.IsCollisionsEnabled();
            if (RibbonButton(ICON_FA_CUBES_STACKED, "Collide", "Collisions: moved objects stay out of other objects. Dragging an object or the move "
                             "gizmo's centre puts it on the surface under the cursor, the move arrows stop where it touches another object "
                             "(like Roblox Studio). Off: objects move freely through each other", collisions))
                editorState.SetCollisionsEnabled(!collisions);
            ImGui::SameLine();
            ImGui::BeginGroup();
            ImGui::Dummy(ImVec2(0, 8));
            float snapValue = editorState.GetSnapValue();
            ImGui::SetNextItemWidth(64.0f);
            if (ImGui::DragFloat("##snapvalue", &snapValue, 0.05f, 0.01f, 100.0f, "%.2f m"))
                editorState.SetSnapValue(std::max(snapValue, 0.01f));
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("Move snap step in metres: with Snap on, the Move tool moves objects in steps of this size.\n"
                                  "It does not change the object's size. Rotation snaps to 15 degrees.");
            ImGui::TextDisabled(" Snap step");
            ImGui::EndGroup();
            EndRibbonGroup(g, top);
        };
        auto insertButton = [&](const char* icon, const char* label, auto create) {
            if (RibbonButton(icon, label, nullptr))
            {
                Entity e = create();
                if (e) SelectEntityEverywhere(e);
            }
        };
        auto primitive = [&](const char* name, MeshType type) {
            return [this, name, type]() {
                Entity e = m_ActiveScene->CreateEntity(name);
                auto& mr = e.AddComponent<MeshRendererComponent>();
                mr.Type = type;
                AssetActions::AddPrimitiveCollider(e);
                return e;
            };
        };

        auto drawTab = [&]() {
        switch (m_RibbonTab)
        {
            case 0: // HOME
            {
                auto g = BeginRibbonGroup("Clipboard", 1);
                if (RibbonButton(ICON_FA_PASTE, "Paste", "Paste (Ctrl+V)", false, 0.0f, editorState.HasClipboardData())) EditPaste();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_COPY, "Copy", "Copy (Ctrl+C)", false, 0.0f, (bool)selected)) EditCopy();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_SCISSORS, "Cut", "Cut (Ctrl+X)", false, 0.0f, (bool)selected)) EditCut();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_CLONE, "Duplicate", "Duplicate (Ctrl+D)", false, 0.0f, (bool)selected)) EditDuplicate();
                EndRibbonGroup(g, top);
                toolsGroup();
                snapGroup();
                g = BeginRibbonGroup("Insert");
                if (RibbonButton(ICON_FA_SQUARE_PLUS, "Insert", "Insert a GameObject")) ImGui::OpenPopup("##RibbonInsert");
                if (ImGui::BeginPopup("##RibbonInsert"))
                {
                    Entity created = HierarchyPanel::DrawCreateMenuItems(m_ActiveScene.get(), Entity{});
                    if (created) SelectEntityEverywhere(created);
                    ImGui::EndPopup();
                }
                ImGui::SameLine();
                // Shape: adds a basic shape (the "Part" in Roblox); the shape is chosen with the
                // arrow
                if (RibbonButton(ICON_FA_SHAPES, "Shape", "Insert a basic shape (cube, sphere, cylinder, plane)"))
                    ImGui::OpenPopup("##RibbonShape");
                if (ImGui::BeginPopup("##RibbonShape"))
                {
                    struct ShapeItem { const char* Icon; const char* Name; MeshType Type; };
                    const ShapeItem shapes[] = { { ICON_FA_CUBE, "Cube", MeshType::Cube }, { ICON_FA_CIRCLE, "Sphere", MeshType::Sphere },
                                                 { ICON_FA_DATABASE, "Cylinder", MeshType::Cylinder }, { ICON_FA_SQUARE, "Plane", MeshType::Plane } };
                    for (const auto& item : shapes)
                    {
                        std::string label = std::string(item.Icon) + "  " + item.Name;
                        if (ImGui::MenuItem(label.c_str()))
                        {
                            Entity e = primitive(item.Name, item.Type)();
                            if (e) SelectEntityEverywhere(e);
                        }
                    }
                    ImGui::EndPopup();
                }
                ImGui::SameLine();
                insertButton(ICON_FA_LIGHTBULB, "Light", [this]() { Entity e = m_ActiveScene->CreateEntity("Point Light"); e.AddComponent<PointLightComponent>(); e.GetComponent<TransformComponent>().Position = { 0, 3, 0 }; return e; });
                ImGui::SameLine();
                insertButton(ICON_FA_MOUNTAIN_SUN, "Terrain", [this]() { m_ShowTerrain = true; return TerrainPanel::CreateTerrain(m_ActiveScene.get()); });
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Edit", 2);
                if (RibbonButton(ICON_FA_CROSSHAIRS, "Focus", "Frame selected (F)", false, 0.0f, (bool)selected) && m_ViewportPanel) m_ViewportPanel->FrameSelected();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_TRASH, "Delete", "Delete (Del)", false, 0.0f, (bool)selected)) EditDelete();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_ROTATE_LEFT, "Undo", "Undo (Ctrl+Z)", false, 0.0f, UndoRedoManager::Get().CanUndo())) PerformUndo();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_ROTATE_RIGHT, "Redo", "Redo (Ctrl+Y)", false, 0.0f, UndoRedoManager::Get().CanRedo())) PerformRedo();
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Scene");
                if (RibbonButton(ICON_FA_FILE, "New", "New scene (Ctrl+N)")) RequestNewScene();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_FOLDER_OPEN, "Open", "Open scene (Ctrl+O)")) OpenScene();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_FLOPPY_DISK, "Save", "Save scene (Ctrl+S)")) SaveScene();
                EndRibbonGroup(g, top);
                break;
            }
            case 1: // CREATE
            {
                toolsGroup();
                auto g = BeginRibbonGroup("Parts");
                insertButton(ICON_FA_CUBE, "Block", primitive("Block", MeshType::Cube));
                ImGui::SameLine();
                insertButton(ICON_FA_CIRCLE, "Sphere", primitive("Sphere", MeshType::Sphere));
                ImGui::SameLine();
                insertButton(ICON_FA_DATABASE, "Cylinder", primitive("Cylinder", MeshType::Cylinder));
                ImGui::SameLine();
                insertButton(ICON_FA_SQUARE, "Plane", primitive("Plane", MeshType::Plane));
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Physics");
                bool hasRb = selected && selected.HasComponent<RigidbodyComponent>();
                bool anchored = hasRb && selected.GetComponent<RigidbodyComponent>().Type == RigidbodyComponent::BodyType::Static;
                if (RibbonButton(ICON_FA_ANCHOR, "Anchor", "Make the selection static (anchored)", anchored, 0.0f, (bool)selected))
                {
                    if (!selected.HasComponent<RigidbodyComponent>()) selected.AddComponent<RigidbodyComponent>();
                    if (!selected.HasComponent<BoxColliderComponent>() && !selected.HasComponent<SphereColliderComponent>() && !selected.HasComponent<CapsuleColliderComponent>())
                        selected.AddComponent<BoxColliderComponent>();
                    auto& rb = selected.GetComponent<RigidbodyComponent>();
                    rb.Type = anchored ? RigidbodyComponent::BodyType::Dynamic : RigidbodyComponent::BodyType::Static;
                }
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_WEIGHT_HANGING, "Physics", "Add a dynamic rigidbody + collider", hasRb && !anchored, 0.0f, (bool)selected))
                {
                    if (!selected.HasComponent<RigidbodyComponent>()) selected.AddComponent<RigidbodyComponent>().Type = RigidbodyComponent::BodyType::Dynamic;
                    if (!selected.HasComponent<BoxColliderComponent>() && !selected.HasComponent<SphereColliderComponent>())
                    {
                        if (selected.HasComponent<MeshRendererComponent>() && selected.GetComponent<MeshRendererComponent>().Type == MeshType::Sphere)
                            selected.AddComponent<SphereColliderComponent>();
                        else
                            selected.AddComponent<BoxColliderComponent>();
                    }
                }
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Effects", 1);
                for (const char* preset : { "Fire", "Smoke", "Sparks", "Explosion", "Rain" })
                {
                    static const char* icons[] = { ICON_FA_FIRE, ICON_FA_SMOG, ICON_FA_BOLT, ICON_FA_BURST, ICON_FA_CLOUD_RAIN };
                    static const char* names[] = { "Fire", "Smoke", "Sparks", "Explosion", "Rain" };
                    int idx = 0;
                    for (int k = 0; k < 5; ++k) if (std::string(names[k]) == preset) idx = k;
                    if (idx > 0) ImGui::SameLine();
                    insertButton(icons[idx], preset, [this, preset]() {
                        Entity e = m_ActiveScene->CreateEntity(preset);
                        ParticleSystem::ApplyPreset(e.AddComponent<ParticleSystemComponent>(), preset);
                        return e;
                    });
                }
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Environment", 2);
                insertButton(ICON_FA_MOUNTAIN_SUN, "Terrain", [this]() { m_ShowTerrain = true; return TerrainPanel::CreateTerrain(m_ActiveScene.get()); });
                ImGui::SameLine();
                insertButton(ICON_FA_GLOBE, "Reflection", [this]() { Entity e = m_ActiveScene->CreateEntity("Reflection Probe"); e.AddComponent<ReflectionProbeComponent>(); return e; });
                ImGui::SameLine();
                insertButton(ICON_FA_CHESS_BOARD, "Hex Board", [this]() {
                    m_ShowTilePalette = true;
                    m_PendingFocusWindow = "###TilePalette";
                    return TilePalettePanel::CreateTilemap(m_ActiveScene.get(), GridLayout::HexagonPointyTop, GridPlane::XZ, true);
                });
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_TABLE_CELLS, "Tiles", "Open the Palette on Tiles", m_ShowTilePalette))
                {
                    m_ShowTilePalette = true;
                    Palette::SetCategory(Palette::Tiles);
                    m_PendingFocusWindow = "###TilePalette";
                }
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_SUN, "Lighting", "Open the Lighting window", m_ShowLighting)) { m_ShowLighting = true; m_PendingFocusWindow = "Lighting"; }
                EndRibbonGroup(g, top);
                break;
            }
            case 2: // PLAY
            {
                auto g = BeginRibbonGroup("Emulation");
                ImGui::BeginGroup();
                ImGui::Dummy(ImVec2(0, 6));
                auto& gv = GameViewSettings::Get();
                ImGui::SetNextItemWidth(190.0f);
                if (ImGui::BeginCombo("##emu", (std::string(ICON_FA_MOBILE_SCREEN "  ") + gv.Current().Name).c_str()))
                {
                    for (int i = 0; i < (int)gv.Presets.size(); ++i)
                        if (ImGui::Selectable(gv.Presets[(size_t)i].Name.c_str(), gv.Selected == i))
                            gv.Selected = i;
                    ImGui::EndCombo();
                }
                ImGui::Checkbox("Maximize On Play", &gv.MaximizeOnPlay);
                ImGui::EndGroup();
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Audio");
                if (RibbonButton(gv.MuteAudio ? ICON_FA_VOLUME_XMARK : ICON_FA_VOLUME_HIGH, gv.MuteAudio ? "Unmute" : "Mute", "Mute game audio", gv.MuteAudio)) gv.MuteAudio = !gv.MuteAudio;
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_SLIDERS, "Mixer", "Audio Mixer", m_ShowAudioMixer)) m_ShowAudioMixer = !m_ShowAudioMixer;
                EndRibbonGroup(g, top);
                g = BeginRibbonGroup("Capture");
                if (RibbonButton(ICON_FA_CAMERA, "Screenshot", "Save a screenshot of the Game view") && m_GamePanel) m_GamePanel->RequestScreenshot();
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_CHART_SIMPLE, "Stats", "Statistics overlay", m_ShowStats)) m_ShowStats = !m_ShowStats;
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_GAUGE_HIGH, "Profiler", "CPU / GPU frame profiler (Ctrl+7)", m_ShowProfiler))
                {
                    m_ShowProfiler = !m_ShowProfiler;
                    if (m_ShowProfiler) m_PendingFocusWindow = "###Profiler";
                }
                EndRibbonGroup(g, top);
                break;
            }
            case 3: // VIEW
            {
                auto g = BeginRibbonGroup("Windows", 1);
                struct W { const char* Icon; const char* Name; bool* Flag; };
                W wins[] = {
                    { ICON_FA_SITEMAP, "Hierarchy", &m_ShowHierarchy }, { ICON_FA_SLIDERS, "Inspector", &m_ShowInspector },
                    { ICON_FA_FOLDER_TREE, "Assets", &m_ShowContentBrowser }, { ICON_FA_LIST, "Log", &m_ShowLog },
                    { ICON_FA_TERMINAL, "Console", &m_ShowConsole }, { ICON_FA_SUN, "Lighting", &m_ShowLighting },
                    { ICON_FA_MUSIC, "Mixer", &m_ShowAudioMixer }, { ICON_FA_OBJECT_UNGROUP, "Sprites", &m_ShowSpriteEditor },
                    { ICON_FA_MOUNTAIN_SUN, "Terrain", &m_ShowTerrain }, { ICON_FA_TABLE_CELLS, "Tiles", &m_ShowTilePalette },
                    { ICON_FA_GAMEPAD, "Game", &m_ShowGame }, { ICON_FA_GAUGE_HIGH, "Profiler", &m_ShowProfiler },
                    { ICON_FA_TOWER_BROADCAST, "Network", &m_ShowMultiplayer }, { ICON_FA_FILM, "Timeline", &m_ShowTimeline },
                    { ICON_FA_CLAPPERBOARD, "Animation", &m_ShowAnimation },
                };
                for (int i = 0; i < (int)(sizeof(wins) / sizeof(wins[0])); ++i)
                {
                    if (i > 0) ImGui::SameLine();
                    if (RibbonButton(wins[i].Icon, wins[i].Name, nullptr, *wins[i].Flag)) *wins[i].Flag = !*wins[i].Flag;
                }
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_PERSON_RUNNING, "Animator", nullptr, m_AnimatorPanel && m_AnimatorPanel->IsOpen()) && m_AnimatorPanel)
                    m_AnimatorPanel->SetOpen(!m_AnimatorPanel->IsOpen());
                ImGui::SameLine();
                if (m_CodeEditorPanel && RibbonButton(ICON_FA_CODE, "Code", nullptr, m_CodeEditorPanel->GetIsOpen()))
                    m_CodeEditorPanel->GetIsOpen() = !m_CodeEditorPanel->GetIsOpen();
                ImGui::SameLine();
                if (m_VisualScriptPanel && RibbonButton(ICON_FA_DIAGRAM_PROJECT, "Visual", "Visual Script editor", m_VisualScriptPanel->GetIsOpen()))
                    m_VisualScriptPanel->GetIsOpen() = !m_VisualScriptPanel->GetIsOpen();
                ImGui::SameLine();
                // 199: UI Editor (the selected canvas or UI element opens)
                if (m_UIEditorPanel && RibbonButton(ICON_FA_OBJECT_GROUP, "UI", "UI Editor: design Screen Space canvases (HUD, menus)", m_UIEditorPanel->IsOpen()))
                {
                    if (m_UIEditorPanel->IsOpen())
                        m_UIEditorPanel->Close();
                    else if (!m_UIEditorPanel->Open(EditorState::Get().GetSelectedEntity()))
                        m_UIEditorPanel->Show();
                }
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_BUG, "UI Debug", "UI Debugger: live UI tree, states and events (Widget Reflector)", m_ShowUIDebugger))
                    m_ShowUIDebugger = !m_ShowUIDebugger;
                EndRibbonGroup(g, top);
                if (m_ViewportPanel)
                {
                    g = BeginRibbonGroup("Show");
                    auto& vo = m_ViewportPanel->GetViewOptions();
                    if (RibbonButton(ICON_FA_BORDER_ALL, "Grid", nullptr, vo.Grid)) vo.Grid = !vo.Grid;
                    ImGui::SameLine();
                    if (RibbonButton(ICON_FA_LOCATION_CROSSHAIRS, "Gizmos", nullptr, vo.Gizmos)) vo.Gizmos = !vo.Gizmos;
                    ImGui::SameLine();
                    if (RibbonButton(ICON_FA_CLOCK, "Realtime", "Play all particles and animated materials in the Scene view", vo.Realtime)) vo.Realtime = !vo.Realtime;
                    ImGui::SameLine();
                    bool is2D = m_ViewportPanel->GetEditorCamera().Is2D();
                    if (RibbonButton(is2D ? ICON_FA_SQUARE : ICON_FA_CUBE, is2D ? "2D" : "3D", "Toggle 2D / 3D scene view"))
                        m_ViewportPanel->GetEditorCamera().SetCameraMode(is2D ? EditorCameraMode::Perspective3D : EditorCameraMode::Orthographic2D);
                    EndRibbonGroup(g, top);
                }
                break;
            }
            case 4: // ADDONS
            {
                auto g = BeginRibbonGroup("Manage");
                if (RibbonButton(ICON_FA_PUZZLE_PIECE, "Addons", "Open the Addon Manager", m_ShowAddonManager))
                {
                    m_ShowAddonManager = !m_ShowAddonManager;
                    if (m_ShowAddonManager) m_PendingFocusWindow = "###AddonManager";
                }
                ImGui::SameLine();
                if (RibbonButton(ICON_FA_ARROWS_ROTATE, "Reload", "Reload all addons (after editing their scripts)"))
                    AddonHost::Get().ReloadAll();
                EndRibbonGroup(g, top);
                // Every enabled addon: its own group (tool buttons + prefab insertion + panels). The
                // groups that do not fit on the ribbon are gathered as submenus in the menu of the "More"
                // button at the very end.
                int shown = 0;
                std::vector<AddonHost::Instance*> overflow;
                ImFont* ribbonFont = ImGui::GetFont();
                auto itemWidth = [&](const char* label) { return std::max(44.0f, ribbonFont->CalcTextSizeA(12.0f, FLT_MAX, 0.0f, label).x + 14.0f); };
                const float moreWidth = 70.0f;
                const float limitX = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - moreWidth;
                for (auto& inst : AddonHost::Get().GetInstances())
                {
                    const auto& m = inst->Manifest;
                    if (inst->Buttons.empty() && m.Inserts.empty() && inst->Panels.empty())
                        continue;
                    float groupW = 16.0f;
                    for (auto& b : inst->Buttons) groupW += itemWidth(b.Label.c_str()) + 8.0f;
                    for (auto& ins : m.Inserts) groupW += itemWidth(ins.Name.c_str()) + 8.0f;
                    for (auto& pnl : inst->Panels) groupW += itemWidth(pnl.Title.c_str()) + 8.0f;
                    groupW = std::max(groupW, ImGui::CalcTextSize(m.Name.c_str()).x + 16.0f);
                    if (!overflow.empty() || ImGui::GetCursorScreenPos().x + groupW > limitX)
                    {
                        overflow.push_back(inst.get());
                        continue;
                    }
                    ImGui::PushID(m.Id.c_str());
                    auto ag = BeginRibbonGroup(m.Name.c_str());
                    int n = 0;
                    for (auto& b : inst->Buttons)
                    {
                        if (n++) ImGui::SameLine();
                        ImGui::PushID(n);
                        if (RibbonButton(UI::IconFromName(b.Icon), b.Label.c_str(), b.Tooltip.empty() ? nullptr : b.Tooltip.c_str()))
                            AddonHost::Get().Run(*inst, b.Method, b.Label);
                        ImGui::PopID();
                    }
                    for (auto& ins : m.Inserts)
                    {
                        if (n++) ImGui::SameLine();
                        ImGui::PushID(n);
                        if (RibbonButton(UI::IconFromName(ins.Icon), ins.Name.c_str(), ins.Tooltip.empty() ? "Insert into the scene" : ins.Tooltip.c_str()))
                            if (Entity e = SpawnAddonInsert(m, ins)) SelectEntityEverywhere(e);
                        ImGui::PopID();
                    }
                    for (auto& p : inst->Panels)
                    {
                        if (n++) ImGui::SameLine();
                        ImGui::PushID(n);
                        if (RibbonButton(ICON_FA_WINDOW_MAXIMIZE, p.Title.c_str(), "Show / hide this addon panel", p.Open))
                        {
                            p.Open = !p.Open;
                            p.Focus = p.Open;
                        }
                        ImGui::PopID();
                    }
                    EndRibbonGroup(ag, top);
                    ImGui::PopID();
                    ++shown;
                }
                if (!overflow.empty())
                {
                    auto mg = BeginRibbonGroup("More");
                    std::string moreLabel = std::to_string(overflow.size()) + " more";
                    if (RibbonButton(ICON_FA_ELLIPSIS, moreLabel.c_str(), "Addons that do not fit on the ribbon"))
                        ImGui::OpenPopup("##AddonOverflow");
                    if (ImGui::BeginPopup("##AddonOverflow"))
                    {
                        for (AddonHost::Instance* inst : overflow)
                        {
                            const auto& m = inst->Manifest;
                            ImGui::PushID(m.Id.c_str());
                            std::string title = std::string(UI::IconFromName(m.Icon)) + "  " + m.Name;
                            if (ImGui::BeginMenu(title.c_str()))
                            {
                                for (auto& b : inst->Buttons)
                                {
                                    std::string item = std::string(UI::IconFromName(b.Icon)) + "  " + b.Label;
                                    if (ImGui::MenuItem(item.c_str()))
                                        AddonHost::Get().Run(*inst, b.Method, b.Label);
                                    if (!b.Tooltip.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", b.Tooltip.c_str());
                                }
                                for (auto& ins : m.Inserts)
                                {
                                    std::string item = std::string(UI::IconFromName(ins.Icon)) + "  " + ins.Name;
                                    if (ImGui::MenuItem(item.c_str()))
                                        if (Entity e = SpawnAddonInsert(m, ins)) SelectEntityEverywhere(e);
                                    if (!ins.Tooltip.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ins.Tooltip.c_str());
                                }
                                for (auto& pnl : inst->Panels)
                                {
                                    std::string item = std::string(ICON_FA_WINDOW_MAXIMIZE) + "  " + pnl.Title;
                                    if (ImGui::MenuItem(item.c_str(), nullptr, pnl.Open))
                                    {
                                        pnl.Open = !pnl.Open;
                                        pnl.Focus = pnl.Open;
                                    }
                                }
                                ImGui::EndMenu();
                            }
                            ImGui::PopID();
                        }
                        ImGui::EndPopup();
                    }
                    EndRibbonGroup(mg, top);
                }
                if (shown == 0 && overflow.empty())
                {
                    auto hint = BeginRibbonGroup("Get Started");
                    ImGui::BeginGroup();
                    ImGui::Dummy(ImVec2(0, 8));
                    ImGui::TextDisabled("No addon tools yet.");
                    ImGui::TextDisabled("Install addons from the Addon Manager catalog.");
                    ImGui::EndGroup();
                    EndRibbonGroup(hint, top);
                }
                break;
            }
            default: break;
        }
        };

        // The buttons' widths for this tab: from what the tab measured the last time it was drawn. A tab that was never drawn is first laid out in a
        // hidden one-pixel child, so its first visible frame already has the final widths (no jump). The ADDONS tab puts what does not fit into its
        // "More" menu by itself
        struct TabWidth { float Content = 0.0f; std::vector<RibbonGroupWidth> Groups; };   // Content: at full size
        static TabWidth s_TabWidths[5];
        TabWidth& tabWidth = s_TabWidths[std::clamp(m_RibbonTab, 0, 4)];
        const ImVec2 ribbonSize(ImGui::GetContentRegionAvail().x - playGroupW, 74.0f);
        const ImGuiWindowFlags ribbonFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground;
        auto drawMeasured = [&]() {
            s_Ribbon.Saved = 0.0f;
            s_Ribbon.Groups.clear();
            const float startX = ImGui::GetCursorScreenPos().x;
            drawTab();
            tabWidth.Content = ImGui::GetCursorScreenPos().x - startX + s_Ribbon.Saved;
            tabWidth.Groups = s_Ribbon.Groups;
        };
        const ImVec2 ribbonPos = ImGui::GetCursorScreenPos();
        s_Ribbon.Squeeze = 0.0f;
        s_Ribbon.StackUpTo = 0;
        if (tabWidth.Content <= 0.0f && m_RibbonTab != 4)
        {
            if (ImGui::BeginChild("##ribbonmeasure", ImVec2(1.0f, 1.0f), ImGuiChildFlags_None, ribbonFlags | ImGuiWindowFlags_NoInputs))
                drawMeasured();
            ImGui::EndChild();
            ImGui::SetCursorScreenPos(ribbonPos);
        }
        if (m_RibbonTab != 4)
        {
            int lastOrder = 0;
            for (const RibbonGroupWidth& group : tabWidth.Groups)
                lastOrder = std::max(lastOrder, group.StackOrder);
            for (int upTo = 0; upTo <= lastOrder; ++upTo)
            {
                float width = tabWidth.Content, margins = 0.0f;
                for (const RibbonGroupWidth& group : tabWidth.Groups)
                    if (group.StackOrder > 0 && group.StackOrder <= upTo)
                        width -= group.FullWidth() - group.StackedWidth();
                    else
                        margins += group.Full - group.Compact;
                s_Ribbon.StackUpTo = upTo;
                s_Ribbon.Squeeze = margins > 0.0f ? std::clamp((width - ribbonSize.x) / margins, 0.0f, 1.0f) : 0.0f;
                if (width - margins <= ribbonSize.x)
                    break;
            }
        }
        ImGui::BeginChild("##ribbon", ribbonSize, ImGuiChildFlags_None, ribbonFlags);
        drawMeasured();
        ImGui::EndChild();

        // ---- Right (on every tab): play + record
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - playGroupW, top));
        {
            const bool playing = editorState.IsPlaying();
            const bool paused = editorState.IsPaused();
            const bool editing = editorState.IsEditing();
            ImVec2 p = ImGui::GetCursorScreenPos();
            dl->AddLine(ImVec2(p.x - 4.0f, top + 4.0f), ImVec2(p.x - 4.0f, top + 68.0f), ImGui::GetColorU32(ImGuiCol_Separator));
            if (RibbonButton(editing ? ICON_FA_PLAY : ICON_FA_STOP, editing ? "Play" : "Stop", "Play / Stop (Ctrl+P)", !editing, 46.0f))
            {
                if (editing) OnPlayButtonPressed();
                else OnStopButtonPressed();
            }
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_PAUSE, paused ? "Resume" : "Pause", "Pause / Resume (Ctrl+Shift+P)", paused, 46.0f, !editing))
            {
                if (paused) OnPlayButtonPressed();
                else OnPauseButtonPressed();
            }
            ImGui::SameLine();
            if (RibbonButton(ICON_FA_FORWARD_STEP, "Step", "Step one frame (Ctrl+Alt+P)", false, 46.0f, !editing))
            {
                if (playing) OnPauseButtonPressed();
                m_StepFrame = true;
            }
            ImGui::SameLine();
            const bool recording = Recorder::IsRecording();
            char recLabel[32];
            int secs = (int)Recorder::GetElapsedSeconds();
            snprintf(recLabel, sizeof(recLabel), recording ? "%02d:%02d" : "Record", secs / 60, secs % 60);
            ImGui::PushStyleColor(ImGuiCol_Text, recording ? ImVec4(1.0f, 0.35f, 0.35f, 1.0f) : ImVec4(0.95f, 0.30f, 0.30f, 1.0f));
            if (RibbonButton(recording ? ICON_FA_SQUARE : ICON_FA_CIRCLE, recLabel,
                             recording ? "Stop recording" : "Record the view in front (Viewport or Game)", recording, 52.0f, true, "RecordButton"))
            {
                if (recording)
                    Recorder::Stop();
                else
                {
                    std::string recordError;
                    if (!StartRecording(RecordViewportInFront(), &recordError))
                        CQ_CORE_ERROR("Recording could not start: {0}", recordError);
                }
            }
            ImGui::PopStyleColor();
            ImGui::SameLine(0, 0);
            const bool recordingNow = recording;
            (void)recordingNow;
            // The arrow icon exactly in the middle of the box: centred to the pixel by the glyph's visible
            // (ink) bounds; text alignment uses the advance width and pushed the arrow ~1 px to the left
            const float caretWidth = std::max(20.0f, ImGui::CalcTextSize(ICON_FA_CARET_DOWN).x + 12.0f);
            const ImVec2 caretPos = ImGui::GetCursorScreenPos();
            if (ImGui::Button("##recopts", ImVec2(caretWidth, 54.0f)))
                ImGui::OpenPopup("##RecorderSettings");
            if (ImFontGlyph* glyph = ImGui::GetFontBaked()->FindGlyphNoFallback((ImWchar)0xf0d7))
            {
                float x = std::round(caretPos.x + caretWidth * 0.5f - (glyph->X0 + glyph->X1) * 0.5f);
                float y = std::round(caretPos.y + 54.0f * 0.5f - (glyph->Y0 + glyph->Y1) * 0.5f);
                ImGui::GetWindowDrawList()->AddText(ImVec2(x, y), ImGui::GetColorU32(ImGuiCol_Text), ICON_FA_CARET_DOWN);
            }
            // The menu has a width of its own (a popup is only as wide as its content, and property rows take the width they are given: the menu
            // was as narrow as its title, with cut labels and fields a few pixels wide). Both columns are measured from the longest texts, so they
            // fit with every font size
            const float recLabelWidth = ImGui::CalcTextSize("Max Duration (s)").x + ImGui::GetFontSize() * 1.5f;
            const float recFieldWidth = ImGui::CalcTextSize("3840 x 2160 (4K)").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetFontSize() * 4.0f;
            const ImVec2 recPadding(14.0f, 12.0f);
            ImGui::SetNextWindowSizeConstraints(ImVec2(recLabelWidth + recFieldWidth + recPadding.x * 2.0f, 0.0f),
                                                ImVec2(recLabelWidth + recFieldWidth + recPadding.x * 2.0f, FLT_MAX));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, recPadding);
            const bool recorderMenu = ImGui::BeginPopup("##RecorderSettings");
            ImGui::PopStyleVar();
            if (recorderMenu)
            {
                auto& rs = Recorder::Settings();
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 7.0f));
                ImGui::TextUnformatted(ICON_FA_VIDEO "  Recorder");
                ImGui::Separator();
                ImGui::Spacing();
                UI::SetLabelRatio(recLabelWidth / (recLabelWidth + recFieldWidth));
                ImGui::BeginDisabled(recording);
                const char* formats[] = { "MP4 (MPEG-4)", "WebM (VP9)", "GIF", "PNG Sequence" };
                UI::ComboEnum("Format", rs.Format, formats, 4);
                const int fpsValues[] = { 24, 30, 60, 120 };
                const char* fpsNames[] = { "24", "30", "60", "120" };
                int fpsIndex = 1;
                for (int i = 0; i < 4; ++i) if (fpsValues[i] == rs.FrameRate) fpsIndex = i;
                if (UI::Combo("Frame Rate", fpsIndex, fpsNames, 4))
                    rs.FrameRate = fpsValues[fpsIndex];
                UI::SliderFloat("Quality", rs.Quality, 0.0f, 1.0f);
                // The full output resolution (Unity Recorder "Output Resolution"): the Game View size or the typed width x height
                {
                    const char* sizeNames[] = { "Game View", "Custom", "3840 x 2160 (4K)", "2560 x 1440", "1920 x 1080", "1280 x 720", "1080 x 1920", "1080 x 1080" };
                    const int sizeW[] = { 0, -1, 3840, 2560, 1920, 1280, 1080, 1080 }, sizeH[] = { 0, -1, 2160, 1440, 1080, 720, 1920, 1080 };
                    int si = rs.OutputWidth > 0 ? 1 : 0;
                    for (int i = 2; i < 8; ++i) if (rs.OutputWidth == sizeW[i] && rs.OutputHeight == sizeH[i]) si = i;
                    if (UI::Combo("Output Resolution", si, sizeNames, 8, "Exact size of the video or of the pictures. A different shape is fitted with black bars."))
                    {
                        if (si == 0) { rs.OutputWidth = rs.OutputHeight = 0; }
                        else if (si == 1) { if (rs.OutputWidth <= 0) { rs.OutputWidth = 1920; rs.OutputHeight = 1080; } }
                        else { rs.OutputWidth = sizeW[si]; rs.OutputHeight = sizeH[si]; }
                    }
                    if (rs.OutputWidth > 0)
                    {
                        UI::DragInt("Width", rs.OutputWidth, 2.0f, 16, 8192);
                        UI::DragInt("Height", rs.OutputHeight, 2.0f, 16, 8192);
                    }
                    else
                        UI::SliderFloat("Resolution Scale", rs.ResolutionScale, 0.25f, 1.0f);
                }
                UI::Checkbox("Record Audio", rs.RecordAudio, "The game's sound goes into the video (MP4: AAC, WebM: Opus; PNG: audio.wav). Not with GIF or Fixed Time Step.");
                UI::DragFloat("Max Duration (s)", rs.MaxDuration, 0.5f, 0.0f, 3600.0f, "%.0f", "0 = unlimited");
                UI::Checkbox("Start With Play", rs.StartWithPlay);
                UI::Checkbox("Stop With Play", rs.StopWithPlay);
                UI::Checkbox("Fixed Time Step", rs.FixedTimeStep);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Offline render (like Unreal's Movie Render Queue): the game advances exactly one video frame per\n"
                                      "rendered frame, so the video is smooth even if rendering is slower than real time.\n"
                                      "Sound does not follow (use it for cinematics and timelines).");
                ImGui::EndDisabled();
                UI::SetLabelRatio(0.40f);
                if (Recorder::FFmpegProbeState() == 0 && rs.Format != RecordingFormat::PNGSequence)
                    UI::InfoBox("ffmpeg was not found (Tools/ffmpeg next to the editor, the downloaded copy or PATH): recordings fall back to PNG "
                                "sequences. Run Tools/FFmpeg/fetch-ffmpeg to download it.", UI::InfoType::Warning);
                if (recording)
                    ImGui::Text("Recording: %.1fs, %u frames", Recorder::GetElapsedSeconds(), Recorder::GetFrameCount());
                if (!Recorder::GetLastOutput().empty())
                {
                    // Only the file name, shortened when it does not fit; the full path is in the tooltip
                    const std::string lastName = "Last: " + std::filesystem::path(Recorder::GetLastOutput()).filename().string();
                    const ImVec2 lastPos = ImGui::GetCursorScreenPos();
                    const float lastRight = lastPos.x + ImGui::GetContentRegionAvail().x;
                    const ImVec2 lastSize = ImGui::CalcTextSize(lastName.c_str());
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), lastPos, ImVec2(lastRight, lastPos.y + lastSize.y), lastRight,
                                              lastName.c_str(), lastName.c_str() + lastName.size(), &lastSize);
                    ImGui::PopStyleColor();
                    ImGui::Dummy(ImVec2(lastRight - lastPos.x, lastSize.y));
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", Recorder::GetLastOutput().c_str());
                    if (ImGui::Button(ICON_FA_FOLDER_OPEN " Show in Folder"))
                    {
                        std::filesystem::path out(Recorder::GetLastOutput());
                        std::string dir = (std::filesystem::is_directory(out) ? out : out.parent_path()).string();
#ifdef CQ_PLATFORM_LINUX
                        OpenURL(dir);
#elif defined(CQ_PLATFORM_WINDOWS)
                        RunShell(("explorer \"" + dir + "\"").c_str());
#else
                        RunShell(("open \"" + dir + "\"").c_str());
#endif
                    }
                }
                if (!Recorder::GetLastError().empty())
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, UI::Colors::Warning);
                    ImGui::TextWrapped("%s", Recorder::GetLastError().c_str());
                    ImGui::PopStyleColor();
                }
                ImGui::PopStyleVar();
                ImGui::EndPopup();
            }
        }

        ImGui::End();
        ImGui::PopStyleVar(2);
    }

    void EditorLayer::RenderPanels()
    {
        // Version control states (in the background, every few seconds)
        {
            CQ_PROFILE_SAMPLE("VersionControl.Update", Editor);
            VersionControl::Update();
        }
        // Dragging from the Create menu into the Viewport goes on after the menu closes too (even if the
        // Hierarchy is hidden)
        HierarchyPanel::UpdateCreateDrag();
        if (m_ShowHierarchy && m_HierarchyPanel)
        {
            // In Prefab Mode the root row is the prefab's name (Unity)
            m_HierarchyPanel->SetSceneName(m_PrefabStage.Active ? m_PrefabStage.Path.stem().string()
                                           : m_CurrentScenePath.empty() ? std::string("Untitled") : m_CurrentScenePath.stem().string());
            { StartupTrace::Stage startupStage("HierarchyPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.Hierarchy", Editor); m_HierarchyPanel->OnImGuiRender(); }
        }

        if (m_ShowInspector && m_InspectorPanel)
            { StartupTrace::Stage startupStage("InspectorPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.Inspector", Editor); m_InspectorPanel->OnImGuiRender(); }

        if (m_ShowLighting && m_LightingPanel)
            { CQ_PROFILE_SAMPLE("GUI.Lighting", Editor); m_LightingPanel->OnImGuiRender(&m_ShowLighting); }
        if (m_OcclusionPanel)
        {
            m_OcclusionPanel->SetContext(m_ActiveScene.get());
            m_OcclusionPanel->Tick();
            if (m_ShowOcclusion)
                m_OcclusionPanel->OnImGuiRender(&m_ShowOcclusion);
        }

        if (m_ShowAudioMixer && m_AudioMixerPanel)
            m_AudioMixerPanel->OnImGuiRender(&m_ShowAudioMixer);
        if (m_MultiplayerPanel && m_ShowMultiplayer)
            m_MultiplayerPanel->OnImGuiRender(&m_ShowMultiplayer, !EditorState::Get().IsEditing());
        if (m_TimelinePanel)
        {
            if (m_ShowTimeline)
                m_TimelinePanel->OnImGuiRender(&m_ShowTimeline, !EditorState::Get().IsEditing());
            else
                m_TimelinePanel->StopPreview();   // the previewed objects are restored when the window closes
        }
        if (m_AnimationWindow)
        {
            if (m_ShowAnimation)
                m_AnimationWindow->OnImGuiRender(&m_ShowAnimation, !EditorState::Get().IsEditing());
            else
                m_AnimationWindow->StopPreview();   // Unity: the animated values return when the window closes
        }
        if (m_BuildSettingsPanel && (m_ShowBuildSettings || BuildPipeline::Get().IsRunning()))
        {
            m_ShowBuildSettings = true;
            m_BuildSettingsPanel->OnImGuiRender(&m_ShowBuildSettings);
        }
        if (m_ProfilerPanel)
        {
            if (m_ShowProfiler)
                { CQ_PROFILE_SAMPLE("GUI.Profiler", Editor); m_ProfilerPanel->OnImGuiRender(&m_ShowProfiler); }
            // As in Unity: frame recording only while the window is open (from the next frame on). Not while the performance report records: with the Profiler window
            // closed this switched the recording off again at once, so the report had 0 frames (Intel HD 620 laptop, 0.59.4)
            if (m_PerfReportFramesLeft <= 0 && m_PerfExpStep < 0)   // (the report / the experiments record on their own)
                m_ProfilerPanel->UpdateRecordingState(m_ShowProfiler);
        }

        if (m_ShowSpriteEditor && m_SpriteEditorPanel)
            m_SpriteEditorPanel->OnImGuiRender(&m_ShowSpriteEditor);

        if (m_ShowTerrain && m_TerrainPanel)
            { CQ_PROFILE_SAMPLE("GUI.Terrain", Editor); m_TerrainPanel->OnImGuiRender(&m_ShowTerrain); }

        // 282: when the Palette opens, if it is in its old default place (next to the Hierarchy, from old layout files) or not docked at
        // all, it is moved as a tab into Terrain's pane; a Palette the user moved elsewhere stays where it is
        if (m_ShowTilePalette && !m_PaletteWasShown)
            DockPaletteNextToTerrain();
        m_PaletteWasShown = m_ShowTilePalette;
        if (m_ShowTilePalette && m_TilePalettePanel)
            { CQ_PROFILE_SAMPLE("GUI.Palette", Editor); m_TilePalettePanel->OnImGuiRender(&m_ShowTilePalette); }
        // 306: the front tab in the pane of Terrain and the Palette at startup (the Palette in a 2D project,
        // Terrain in a 3D project)
        SelectStartupToolTab();
        // 199 + 306: when the UI Editor, Blueprint (Visual Script) or Shader Graph opens, the Palette opens in that editor's category
        // (next to Terrain, 282; with the UI Editor, Bind Widgets too). If the editors opened the Palette while it was closed, the
        // Palette closes when all the editors that opened it close; if the user closes the Palette themselves this link breaks
        {
            const auto& hooks = Palette::GetHooks();
            const bool open[3] = {
                m_UIEditorPanel && m_UIEditorPanel->IsOpen(),
                hooks.BlueprintOpen && hooks.BlueprintOpen(),
                hooks.ShaderOpen && hooks.ShaderOpen(),
            };
            static constexpr int kCategory[3] = { Palette::UI, Palette::Blueprint, Palette::Shader };
            for (int i = 0; i < 3; ++i)
            {
                const unsigned bit = 1u << i;
                if (open[i] && !m_GraphEditorWasOpen[i])
                {
                    if (!m_ShowTilePalette || m_PaletteOpenedBy != 0)
                        m_PaletteOpenedBy |= bit;
                    m_ShowTilePalette = true;
                    Palette::SetCategory(kCategory[i]);
                    if (i == 0)
                        m_ShowBindWidgets = true;
                }
                if (!open[i] && m_GraphEditorWasOpen[i])
                {
                    if (i == 0)
                        m_ShowBindWidgets = false;
                    if (m_PaletteOpenedBy & bit)
                    {
                        m_PaletteOpenedBy &= ~bit;
                        if (m_PaletteOpenedBy == 0)
                            m_ShowTilePalette = false;
                    }
                }
                m_GraphEditorWasOpen[i] = open[i];
            }
            if (!m_ShowTilePalette)
                m_PaletteOpenedBy = 0;
        }
        if (m_UIEditorPanel && m_ShowBindWidgets)
            m_BindWidgetsPanel.OnImGuiRender(&m_ShowBindWidgets, m_UIEditorPanel->GetCanvasEntity());
        // 199: UI Debugger (Widget Reflector)
        m_UIDebuggerPanel.SetContext(m_ActiveScene);
        if (!EditorState::Get().IsEditing())
            m_UIDebuggerPanel.CollectEvents();
        if (m_ShowUIDebugger)
            m_UIDebuggerPanel.OnImGuiRender(&m_ShowUIDebugger);
        Palette::FollowFocus();

        if (m_ShowAddonManager && m_AddonManagerPanel)
            m_AddonManagerPanel->OnImGuiRender(&m_ShowAddonManager);
        if (m_ImportActivityPanel)
            m_ImportActivityPanel->OnImGuiRender(&m_ShowImportActivity);
        AddonHost::Get().DrawPanels();

        if (m_ShowProjectSettings && m_ProjectSettingsPanel)
            { StartupTrace::Stage startupStage("ProjectSettingsPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.ProjectSettings", Editor); m_ProjectSettingsPanel->OnImGuiRender(); }

        if (m_ShowContentBrowser && m_ContentBrowserPanel)
            { StartupTrace::Stage startupStage("ContentBrowserPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.ContentBrowser", Editor); m_ContentBrowserPanel->OnImGuiRender(); }
        else if (m_ContentBrowserPanel)
            m_ContentBrowserPanel->ImportPendingDrops();   // files dropped while the panel is closed are imported too

        if (m_ShowLog && m_LogPanel)
            { CQ_PROFILE_SAMPLE("GUI.Log", Editor); m_LogPanel->OnImGuiRender(&m_ShowLog); }

        if (m_ShowConsole && m_ConsolePanel)
            { CQ_PROFILE_SAMPLE("GUI.Console", Editor); m_ConsolePanel->OnImGuiRender(&m_ShowConsole); }

        // Stats is now drawn as a fixed, collapsible overlay in the Scene / Game views


        if (m_AnimatorPanel)
            { StartupTrace::Stage startupStage("AnimatorPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.Animator", Editor); m_AnimatorPanel->OnImGuiRender(); }

        if (m_ShowShaderGraph && m_ShaderEditorPanel)
            { StartupTrace::Stage startupStage("ShaderEditorPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.ShaderEditor", Editor); m_ShaderEditorPanel->OnImGuiRender(); }
        ObjectPicker::Draw();

        if (m_CodeEditorPanel && m_CodeEditorPanel->GetIsOpen())
        {
            { StartupTrace::Stage startupStage("CodeEditorPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.CodeEditor", Editor); m_CodeEditorPanel->OnImGuiRender(); }
        }

        if (m_VisualScriptPanel && m_VisualScriptPanel->GetIsOpen())
            { StartupTrace::Stage startupStage("VisualScriptPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.VisualScript", Editor); m_VisualScriptPanel->OnImGuiRender(); }
        if (m_NodeAssetPanel && m_NodeAssetPanel->GetIsOpen())
            { StartupTrace::Stage startupStage("NodeAssetPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.NodeAsset", Editor); m_NodeAssetPanel->OnImGuiRender(); }
        if (m_TestRunnerPanel && m_TestRunnerPanel->GetIsOpen())
            { StartupTrace::Stage startupStage("TestRunnerPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.TestRunner", Editor); m_TestRunnerPanel->OnImGuiRender(); }
        VersionControlPanel::Get().OnImGuiRender();   // it takes the results of the background jobs while closed too

        if (m_InputActionsEditor)
            m_InputActionsEditor->OnImGuiRender();

        if (m_ShowAIPanel && m_AIPanel)
        {
            m_AIPanel->SetContext(m_ActiveScene);
            m_AIPanel->OnImGuiRender(&m_ShowAIPanel);
        }

        if (m_EditorScene)
            m_EditorScene->SetShowNavMesh(m_ShowNavigation);
        if (m_ShowNavigation)
        {
            ImGui::SetNextWindowSize(ImVec2(420.0f, 560.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("Navigation", &m_ShowNavigation);
            ImGui::TextWrapped("Bakes the walkable area of the geometry inside the NavMesh Surfaces (agent radius, height, max slope and step height "
                               "are set on the surface). Modifiers, Modifier Volumes and Links are applied. Surfaces with Bake On Play bake again "
                               "automatically when the scene changed.");

            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button(ICON_FA_MAP " Bake NavMesh##BakeNavMesh", ImVec2(-1, 40)) && m_EditorScene)
                NavAgents::Bake(*m_EditorScene);
            if (ImGui::Button(ICON_FA_TRASH_CAN " Clear##ClearNavMesh", ImVec2(-1, 0)) && m_EditorScene)
                m_EditorScene->GetNavMesh().Clear();

            ImGui::Spacing();
            if (m_EditorScene)
            {
                const auto& nav = m_EditorScene->GetNavMesh();
                size_t walkable = 0;
                for (size_t i = 0; i < nav.GetCellCount(); ++i)
                    walkable += nav.GetCell((int)i).Area != NavArea_NotWalkable;
                ImGui::Text("Walkable cells: %zu", walkable);
                ImGui::Text("Grid: %d x %d (cell %.3f m)", nav.GetWidth(), nav.GetDepth(), nav.GetSettings().CellSize);
                ImGui::Text("Links: %zu", nav.GetLinks().size());
                ImGui::TextDisabled("The baked area is drawn in blue in the Scene view while this window is open.");
            }

            ImGui::End();
        }

        if (m_ShowGame && m_GamePanel)
            { StartupTrace::Stage startupStage("GamePanel ImGui"); CQ_PROFILE_SAMPLE("GUI.Game", Editor); m_GamePanel->OnImGuiRender(); }
        else if (m_GamePanel)
            m_GamePanel->MarkHidden();
        if (m_UIEditorPanel)
            { StartupTrace::Stage startupStage("UIEditorPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.UIEditor", Editor); m_UIEditorPanel->OnImGuiRender(); }

        if (m_ShowViewport && m_ViewportPanel)
            { StartupTrace::Stage startupStage("ViewportPanel ImGui"); CQ_PROFILE_SAMPLE("GUI.Viewport", Editor); m_ViewportPanel->OnImGuiRender(); }

        ImGui::End(); // DockSpace
    }

    void EditorLayer::OnPlayButtonPressed()
    {
        auto& editorState = EditorState::Get();
        // Play while Prefab Mode is open: the prefab is saved, we return to the scene, then it
        // plays
        if (m_PrefabStage.Active && editorState.IsEditing())
            ClosePrefabMode(true);
        // 199: Bind Widgets — it does not play if required UI elements the scripts expect by name are missing (like a compile
        // error in Unreal)
        if (editorState.IsEditing() && m_ActiveScene)
        {
            std::vector<std::string> missing;
            for (auto h : m_ActiveScene->m_Registry.view<CanvasComponent>())
                for (const auto& m : BindWidgetsPanel::MissingRequired(Entity{ h, m_ActiveScene.get() }))
                    missing.push_back(m);
            if (!missing.empty())
            {
                for (const auto& m : missing)
                    CQ_CORE_ERROR("Bind Widgets: {0}", m);
                CQ_CORE_ERROR("Play stopped: {0} required UI element(s) are missing (see the Bind Widgets panel)", missing.size());
                m_ShowBindWidgets = true;
                return;
            }
        }
        
        if (editorState.IsEditing())
        {
            Visual::Debugger::ClearHits();
            // So the timeline preview is not carried into the game copy
            if (m_TimelinePanel)
                m_TimelinePanel->StopPreview();
            if (m_AnimationWindow)
                m_AnimationWindow->StopPreview();
            if (m_LogPanel)
                m_LogPanel->OnPlay();
            CQ_PROFILE_SAMPLE("Play.Start", Editor);
            // Sprite Atlas: atlases whose sources changed are repacked before Play (as in Unity)
            {
                CQ_PROFILE_SAMPLE("Play.SpriteAtlases", Editor);
                SpriteAtlases::PackAllIfStale();
            }
            // Clone the editor scene directly from memory (no YAML, no disk I/O)
            uint64_t selectedUUID = GetSelectedEntityUUID();
            m_RuntimeScene = std::make_shared<Scene>();
            {
                CQ_PROFILE_SAMPLE("Play.CloneScene", Editor);
                m_RuntimeScene->CloneSceneFrom(m_EditorScene);
            }
            {
                CQ_PROFILE_SAMPLE("Play.RuntimeStart", Editor);
                // The Localization Remaps apply in the game (texture / sound / font substitutes by
                // language)
                Localization::SetRemapsActive(true);
                GodotNodes::InstantiateAutoloads(*m_RuntimeScene);   // Project Settings > Autoload (stays when the scene changes)
                m_RuntimeScene->OnRuntimeStart();
            }
            
            // Turn the active scene into the runtime
            m_ActiveScene = m_RuntimeScene;
            // 274: the Viewport starts showing another scene (the game copy, the UI Widget elements created at start): the
            // temporal history of every anti-aliasing method is reset (otherwise the old image stayed on top for a while)
            if (m_ViewportPanel)
                m_ViewportPanel->GetPostProcessStack().ResetTemporalHistory();
            SceneManager::Reset();
            SceneManager::SetActiveScenePath(m_CurrentScenePath);
            
            // Bind all panels to the new (runtime) scene; the selection moves to the same entity in
            // the clone
            {
                CQ_PROFILE_SAMPLE("Play.RefreshPanels", Editor);
                RefreshAllPanels();
                RestoreSelectionByUUID(selectedUUID);
            }

            // As in Unity: Play brings the game view to the front (the keyboard focus goes to the game); Stop
            // returns to the scene view
            m_ReturnToViewportOnStop = m_ViewportPanel && m_ViewportPanel->IsTabVisible();
            m_PendingFocusWindow = "Game";

            if (Recorder::Settings().StartWithPlay && !Recorder::IsRecording() && m_GamePanel)
                StartRecording(false, nullptr);

            editorState.SetSceneState(SceneState::Play);
        }
        else if (editorState.IsPaused())
        {
            editorState.SetSceneState(SceneState::Play);
        }
    }

    void EditorLayer::LoadRuntimeScene(const std::filesystem::path& path)
    {
        // An in-game scene change: the editor scene does not change, Stop returns to it
        auto scene = std::make_shared<Scene>();
        // DontDestroyOnLoad / Autoload objects to the new scene (before loading: the same handles are free in the
        // empty scene)
        if (m_RuntimeScene)
            scene->AdoptPersistent(*m_RuntimeScene);
        SceneSerializer serializer(scene);
        if (!serializer.Deserialize(path))
        {
            CQ_CORE_ERROR("LoadScene: could not load {0}", path.string());
            return;
        }
        if (m_RuntimeScene)
            scene->FinishAdoption(*m_RuntimeScene);
        SelectEntityEverywhere({});
        if (m_RuntimeScene)
        {
            m_RuntimeScene->OnRuntimeStop(false);
            m_RuntimeScene->StopAllAudio();
        }
        m_RuntimeScene = scene;
        // 295: if Prefab Mode is open during play the panels stay on the prefab; on exit the game's new scene is
        // shown
        if (m_PrefabStage.Active)
            m_PrefabStage.SavedScene = scene;
        else
            m_ActiveScene = scene;
        RefreshAllPanels();
        scene->OnRuntimeStart(false);
        SceneManager::SetActiveScenePath(path);
        CQ_CORE_INFO("Loaded scene {0}", path.filename().string());
    }

    void EditorLayer::OnPauseButtonPressed()
    {
        auto& editorState = EditorState::Get();
        
        if (editorState.IsPlaying())
        {
            editorState.SetSceneState(SceneState::Pause);
        }
    }

    void EditorLayer::OnStopButtonPressed()
    {
        if (Scripting::TestRunner::HasQueuedPlayMode())
            Scripting::TestRunner::CancelPlayMode();
        auto& editorState = EditorState::Get();
        
        if (!editorState.IsEditing())
        {
            // The Game view still holds the last frame of the play: a small project picture is renewed from it (sharp start card / Hub card)
            if (m_ThumbnailSmall && WriteThumbnail(true))
                m_ThumbnailSmall = false;
            // Unity: the open AssetBundles close when Play ends
            AssetBundles::UnloadAll();
            // Save the selected entity's UUID (before the runtime scene is deleted)
            uint64_t selectedUUID = GetSelectedEntityUUID();
            
            // Clear the runtime scene
            if (m_RuntimeScene)
            {
                m_RuntimeScene->OnRuntimeStop();
                m_RuntimeScene->StopAllAudio();
            }
            m_RuntimeScene.reset();
            // Give the cursor the game locked back to the editor
            Input::SetCursorMode(0);
            
            // Stop the editor scene audio too
            if (m_EditorScene)
                m_EditorScene->StopAllAudio();
            
            // Return to the editor scene. 295: a Prefab Mode opened during play stays open (as in Unity); on exit we return to the
            // editor scene
            if (m_PrefabStage.Active)
            {
                m_PrefabStage.SavedScene = m_EditorScene;
                m_EditorScene = m_ActiveScene;
            }
            else
                m_ActiveScene = m_EditorScene;
            // 274: when the game stops, the menu / HUD elements created in the game are deleted; the Viewport's temporal history
            // (TAA, FSR 2, TAAU ... all) is reset, otherwise a faint trail of the menu stayed in the Viewport for a moment
            if (m_ViewportPanel)
                m_ViewportPanel->GetPostProcessStack().ResetTemporalHistory();
            // The language the script chose in the game and the substitute textures loaded by language are undone (the editor
            // shows the real files)
            Localization::SetRemapsActive(false);
            Localization::SetLocale(std::string());
            
            // Bind all panels back to the editor scene
            RefreshAllPanels();
            if (m_ReturnToViewportOnStop)
                m_PendingFocusWindow = "Viewport";
            m_ReturnToViewportOnStop = false;

            if (Recorder::IsRecording() && Recorder::Settings().StopWithPlay)
                Recorder::Stop();

            // Find the selected entity again by UUID
            RestoreSelectionByUUID(selectedUUID);
            
            editorState.SetSceneState(SceneState::Edit);
        }
    }

    void EditorLayer::FileMenu()
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("New Scene", "Ctrl+N"))
            {
                RequestNewScene();
            }

            if (ImGui::MenuItem("Open Scene...", "Ctrl+O"))
            {
                OpenScene();
            }

            if (ImGui::MenuItem("Save Scene", "Ctrl+S"))
            {
                SaveScene();
            }

            if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S"))
            {
                SaveSceneAs();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("New Project"))
            {
                NewProject();
            }

            if (ImGui::MenuItem("Open Project..."))
            {
                OpenProject();
            }

            if (ImGui::MenuItem("Save Project"))
            {
                SaveProject();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Build Settings...", "Ctrl+Shift+B"))
            {
                m_ShowBuildSettings = true;
                m_PendingFocusWindow = "###BuildSettings";
            }
            if (ImGui::MenuItem("Build And Run", nullptr, false, m_BuildSettingsPanel && !BuildPipeline::Get().IsRunning()))
            {
                m_ShowBuildSettings = true;
                std::string err;
                if (!m_BuildSettingsPanel->StartBuild(true, &err))
                    CQ_CORE_ERROR("Build: {0}", err);
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Exit"))
            {
                Conqueror::Application::Get().Close();
            }

            ImGui::EndMenu();
        }
    }

    void EditorLayer::EditMenu()
    {
        if (ImGui::BeginMenu("Edit"))
        {
            auto& state = EditorState::Get();

            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, UndoRedoManager::Get().CanUndo()))
            {
                PerformUndo();
            }

            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, UndoRedoManager::Get().CanRedo()))
            {
                PerformRedo();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Cut", "Ctrl+X", false, state.HasSelection()))
            {
                EditCut();
            }

            if (ImGui::MenuItem("Copy", "Ctrl+C", false, state.HasSelection()))
            {
                EditCopy();
            }

            if (ImGui::MenuItem("Paste", "Ctrl+V", false, state.HasClipboardData()))
            {
                EditPaste();
            }

            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, state.HasSelection()))
            {
                EditDuplicate();
            }

            if (ImGui::MenuItem("Delete", "Delete", false, state.HasSelection()))
            {
                EditDelete();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Select All", "Ctrl+A"))
            {
                EditSelectAll();
            }

            ImGui::EndMenu();
        }
    }

    void EditorLayer::GameObjectMenu()
    {
        if (ImGui::BeginMenu("GameObject"))
        {
            Entity created = HierarchyPanel::DrawCreateMenuItems(m_ActiveScene.get(), Entity{});
            if (created)
                SelectEntityEverywhere(created);

            // Addon prefabs
            bool anyInsert = false;
            for (auto& inst : AddonHost::Get().GetInstances())
                anyInsert |= !inst->Manifest.Inserts.empty();
            if (anyInsert && ImGui::BeginMenu(ICON_FA_PUZZLE_PIECE "  Addons"))
            {
                for (auto& inst : AddonHost::Get().GetInstances())
                {
                    const auto& m = inst->Manifest;
                    if (m.Inserts.empty() || !ImGui::BeginMenu(m.Name.c_str()))
                        continue;
                    for (auto& ins : m.Inserts)
                    {
                        std::string label = std::string(UI::IconFromName(ins.Icon)) + "  " + ins.Name;
                        if (ImGui::MenuItem(label.c_str()))
                            if (Entity e = SpawnAddonInsert(m, ins)) SelectEntityEverywhere(e);
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            Entity selected = EditorState::Get().GetSelectedEntity();
            if (ImGui::MenuItem("Frame Selected", "F", false, (bool)selected) && m_ViewportPanel)
                m_ViewportPanel->FrameSelected();
            if (ImGui::BeginMenu("Create Child", (bool)selected))
            {
                Entity child = HierarchyPanel::DrawCreateMenuItems(m_ActiveScene.get(), selected);
                if (child)
                    SelectEntityEverywhere(child);
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }
    }

    void EditorLayer::FeedGameInput()
    {
        // The keyboard goes to the game only while the game view is focused, new clicks while the mouse is
        // over it (as in Unity)
        const bool playing = !EditorState::Get().IsEditing();
        GameInput::FeedFromImGui(playing && m_GamePanel && (m_GamePanel->IsViewportFocused() || m_GameMouseCaptured),
                                 playing && m_GamePanel && (m_GamePanel->IsViewportHovered() || m_GameMouseCaptured));
    }

    void EditorLayer::AddonsMenu()
    {
        if (ImGui::BeginMenu("Addons"))
        {
            AddonHost::Get().DrawMenuItems();
            ImGui::Separator();
            if (ImGui::MenuItem(ICON_FA_PUZZLE_PIECE "  Addon Manager...", nullptr, m_ShowAddonManager))
            {
                m_ShowAddonManager = true;
                m_PendingFocusWindow = "###AddonManager";
            }
            if (ImGui::MenuItem(ICON_FA_ARROWS_ROTATE "  Reload Addons"))
                AddonHost::Get().ReloadAll();
            ImGui::EndMenu();
        }
    }

    Entity EditorLayer::SpawnAddonInsert(const AddonManifest& addon, const AddonInsertItem& item)
    {
        if (!m_ActiveScene)
            return {};
        glm::vec3 at = m_ViewportPanel ? m_ViewportPanel->GetEditorCamera().GetFocalPoint() : glm::vec3(0.0f);
        Entity created;
        auto action = [&]() { created = AssetActions::SpawnFromAsset(m_ActiveScene.get(), (addon.Directory / item.Prefab).string(), {}, &at); };
        if (auto& undo = m_AddonUndoable)
            undo(addon.Name + ": " + item.Name, action);
        else
            action();
        return created;
    }

    void EditorLayer::SetupAddonHost()
    {
        AddonHost::Hooks hooks;
        hooks.GetScene = [this]() { return m_ActiveScene; };
        hooks.GetSelection = []() { return EditorState::Get().GetSelectedEntities(); };
        hooks.SetSelection = [this](const std::vector<Entity>& sel) {
            if (sel.empty()) { SelectEntityEverywhere({}); return; }
            SelectEntityEverywhere(sel[0]);
            if (sel.size() > 1)
            {
                EditorState::Get().SelectMultipleEntities(sel);
                UpdateHierarchySelection();
            }
        };
        hooks.GetCameraTarget = [this]() { return m_ViewportPanel ? m_ViewportPanel->GetEditorCamera().GetFocalPoint() : glm::vec3(0.0f); };
        hooks.GetCameraPosition = [this]() { return m_ViewportPanel ? m_ViewportPanel->GetEditorCamera().GetPosition() : glm::vec3(0.0f); };
        hooks.Focus = [this](Entity e) {
            SelectEntityEverywhere(e);
            if (m_ViewportPanel) m_ViewportPanel->FrameSelected();
        };
        hooks.IsPlaying = []() { return !EditorState::Get().IsEditing(); };
        hooks.ToolsDockId = [this]() { return m_ToolsDockId; };
        m_AddonUndoable = [this](const std::string& label, const std::function<void()>& action) {
            std::shared_ptr<Scene> scene = m_ActiveScene;
            if (!scene || !EditorState::Get().IsEditing())
            {
                action();
                return;
            }
            std::string before = SceneSnapshotCommand::Capture(scene);
            action();
            if (scene != m_ActiveScene)
                return;
            std::string after = SceneSnapshotCommand::Capture(scene);
            if (after == before)
                return;
            UndoRedoManager::Get().Execute(std::make_shared<SceneSnapshotCommand>(scene, std::move(before), std::move(after), label, [this]() {
                SelectEntityEverywhere({});
                RefreshAllPanels();
            }));
        };
        hooks.Undoable = m_AddonUndoable;
        AddonHost::Get().SetHooks(std::move(hooks));
        if (m_AddonManagerPanel)
            m_AddonManagerPanel->OpenFile = [this](const std::filesystem::path& path) {
                if (m_CodeEditorPanel)
                {
                    m_CodeEditorPanel->OpenFile(path);
                    m_CodeEditorPanel->GetIsOpen() = true;
                }
            };
    }

    void EditorLayer::WindowMenu()
    {
        if (ImGui::BeginMenu("Window"))
        {
            // 280: categories like Unity's Window menu (General, Rendering, Animation, Sequencing, Audio, 2D, Terrain, AI,
            // Analysis ...); the package / version control windows at the top level as in Unity
            if (ImGui::BeginMenu("General"))
            {
                // Like Unity Window > General > Scene / Game: opens it and brings it to the front (it becomes visible even if it was
                // behind another tab)
                if (ImGui::MenuItem("Viewport", nullptr, m_ShowViewport))
                {
                    m_ShowViewport = true;
                    m_PendingFocusWindow = "Viewport";
                }
                if (ImGui::MenuItem("Game", nullptr, m_ShowGame))
                {
                    m_ShowGame = true;
                    m_PendingFocusWindow = "Game";
                }
                ImGui::MenuItem("Hierarchy", nullptr, &m_ShowHierarchy);
                ImGui::MenuItem("Inspector", nullptr, &m_ShowInspector);
                ImGui::MenuItem("Content Browser", nullptr, &m_ShowContentBrowser);
                ImGui::MenuItem("Log", nullptr, &m_ShowLog);
                ImGui::MenuItem("Console (Terminal)", nullptr, &m_ShowConsole);
                ImGui::MenuItem("Project Settings", nullptr, &m_ShowProjectSettings);
                ImGui::MenuItem("Stats", nullptr, &m_ShowStats);
                if (m_TestRunnerPanel)
                    ImGui::MenuItem("Test Runner", nullptr, &m_TestRunnerPanel->GetIsOpen());
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Rendering"))
            {
                ImGui::MenuItem("Lighting", nullptr, &m_ShowLighting);
                ImGui::MenuItem("Occlusion Culling", nullptr, &m_ShowOcclusion);
                ImGui::MenuItem("Shader Graph", nullptr, &m_ShowShaderGraph);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Animation"))
            {
                ImGui::MenuItem("Animation", "Ctrl+6", &m_ShowAnimation);
                if (ImGui::MenuItem("Animator"))
                {
                    if (m_AnimatorPanel) m_AnimatorPanel->SetOpen(true);
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Sequencing"))
            {
                ImGui::MenuItem("Timeline", nullptr, &m_ShowTimeline);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Audio"))
            {
                ImGui::MenuItem("Audio Mixer", nullptr, &m_ShowAudioMixer);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("2D"))
            {
                // 281: the panel's name is "Palette" (the Tiles, UI, Blueprint, Shader categories); the asset type is
                // still "Tile Palette"
                if (ImGui::MenuItem("Palette", nullptr, m_ShowTilePalette))
                {
                    m_ShowTilePalette = !m_ShowTilePalette;
                    if (m_ShowTilePalette)
                        m_PendingFocusWindow = "###TilePalette";
                }
                ImGui::MenuItem("Sprite Editor", nullptr, &m_ShowSpriteEditor);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Terrain"))
            {
                ImGui::MenuItem("Terrain", nullptr, &m_ShowTerrain);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Scripting"))
            {
                if (m_CodeEditorPanel)
                    ImGui::MenuItem("Code Editor", nullptr, &m_CodeEditorPanel->GetIsOpen());
                if (m_VisualScriptPanel)
                    ImGui::MenuItem("Visual Script", nullptr, &m_VisualScriptPanel->GetIsOpen());
                if (m_NodeAssetPanel)
                    ImGui::MenuItem("Graph Editor", nullptr, &m_NodeAssetPanel->GetIsOpen());
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("AI"))
            {
                ImGui::MenuItem("Navigation", nullptr, &m_ShowNavigation);
                ImGui::MenuItem("AI Assistant", nullptr, &m_ShowAIPanel);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Analysis"))
            {
                ImGui::MenuItem("Profiler", "Ctrl+7", &m_ShowProfiler);
                ImGui::MenuItem("Import Activity", nullptr, &m_ShowImportActivity);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Multiplayer"))
            {
                ImGui::MenuItem("Multiplayer", nullptr, &m_ShowMultiplayer);
                ImGui::EndMenu();
            }
            ImGui::Separator();
            ImGui::MenuItem("Addon Manager", nullptr, &m_ShowAddonManager);
            ImGui::MenuItem("Version Control", nullptr, &VersionControlPanel::Get().GetIsOpen());
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout", nullptr, false))
            {
                // Unity Window > Layouts > Default: the default layout (panels that vanished or were dropped in the wrong place
                // return)
                m_ResetLayout = true;
                m_ShowViewport = true;
                m_ShowGame = true;
            }

            ImGui::EndMenu();
        }
    }

    void EditorLayer::HelpMenu()
    {
        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation"))
            {
#ifdef CQ_PLATFORM_LINUX
                OpenURL("https://conquerorsengine.com/documentations");
#elif defined(CQ_PLATFORM_WINDOWS)
                ::Conqueror::OpenUrlWindows("https://conquerorsengine.com/documentations");
#else
                system("open https://conquerorsengine.com/documentations");
#endif
            }

            if (ImGui::MenuItem("About"))
            {
                m_ShowAbout = true;
            }

            ImGui::EndMenu();
        }

        if (m_ShowAbout)
        {
            ImGui::OpenPopup("About Conqueror's Engine");
            m_ShowAbout = false;
        }

        DrawRecoveryPopup();
        DrawUnsavedChangesPopup();
        DrawNewSceneDialog();
        DrawMessagePopup();

        // The position is given every frame right before BeginPopupModal: closed popups coming in between
        // (recovery / unsaved changes) consumed the SetNextWindow* data and the window opened at the top
        // The width by the GPU row (so long driver names do not overflow), not more than 90 % of the screen
        {
            const std::string gfx = std::string(RendererAPI::GetBackendName()) + "  |  " + RendererAPI::GetDeviceDescription();
            const float maxW = ImGui::GetMainViewport()->Size.x * 0.9f;
            const float w = std::clamp(ImGui::CalcTextSize(gfx.c_str()).x + ImGui::GetStyle().WindowPadding.x * 2.0f + 8.0f, 500.0f, std::max(500.0f, maxW));
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
        }
        if (ImGui::BeginPopupModal("About Conqueror's Engine", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImGui::SetCursorPosX((ImGui::GetWindowSize().x - ImGui::CalcTextSize("Conqueror's Engine").x) * 0.5f);
            ImGui::Text("Conqueror's Engine");
            {
                char version[64];
                std::snprintf(version, sizeof(version), "Version %s", EngineVersion);
                ImGui::SetCursorPosX((ImGui::GetWindowSize().x - ImGui::CalcTextSize(version).x) * 0.5f);
                ImGui::TextDisabled("%s", version);
                const std::string gfx = std::string(RendererAPI::GetBackendName()) + "  |  " + RendererAPI::GetDeviceDescription();
                ImGui::SetCursorPosX(std::max(8.0f, (ImGui::GetWindowSize().x - ImGui::CalcTextSize(gfx.c_str()).x) * 0.5f));
                ImGui::TextDisabled("%s", gfx.c_str());
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", gfx.c_str());
            }
            ImGui::Separator();
            ImGui::TextWrapped("Hi, I'm Fazli. I started developing Conqueror's Engine when I was 14, and now at 15 I've decided to publish it under my own company, TurcoLabs. I hope you like it. Thank you very much <3");
            ImGui::Spacing();

            float buttonWidth = 160.0f;
            ImGui::SetCursorPosX((ImGui::GetWindowSize().x - buttonWidth) * 0.5f);
            if (ImGui::Button("Contact Me", ImVec2(buttonWidth, 0)))
            {
#ifdef CQ_PLATFORM_LINUX
                OpenURL("https://www.linkedin.com/in/fazl%C4%B1-%C3%B6zlemi%C5%9F-3929673b0/");
#elif defined(CQ_PLATFORM_WINDOWS)
                ::Conqueror::OpenUrlWindows("https://www.linkedin.com/in/fazl%C4%B1-%C3%B6zlemi%C5%9F-3929673b0/");
#else
                system("open https://www.linkedin.com/in/fazl%C4%B1-%C3%B6zlemi%C5%9F-3929673b0/");
#endif
            }

            ImGui::Spacing();
            {
                const char* license = "\xC2\xA9 2026 TurcoLabs  |  Mozilla Public License 2.0";
                ImGui::SetCursorPosX((ImGui::GetWindowSize().x - ImGui::CalcTextSize(license).x) * 0.5f);
                ImGui::TextDisabled("%s", license);
            }
            ImGui::Separator();
            float closeWidth = 60.0f;
            ImGui::SetCursorPosX((ImGui::GetWindowSize().x - closeWidth) * 0.5f);
            if (ImGui::Button("Close", ImVec2(closeWidth, 0)))
            {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
    }

    void EditorLayer::SyncScriptDebugSetting()
    {
        // In Unity Code Optimization is the user's project setting (UserSettings): read when the
        // project changes
        auto project = Project::GetActive();
        if (project.get() == m_ScriptDebugProject)
            return;
        m_ScriptDebugProject = project.get();
        Scripting::ScriptDebugMode() = false;
        if (!project)
            return;
        const auto path = Project::GetActiveProjectDirectory() / "UserSettings" / "Editor.yaml";
        std::error_code ec;
        if (!std::filesystem::exists(path, ec))
            return;
        try
        {
            YAML::Node root = YAML::LoadFile(path.string());
            Scripting::ScriptDebugMode() = root["ScriptDebugMode"].as<bool>(false);
        }
        catch (...) {}
    }

    void EditorLayer::SaveScriptDebugSetting()
    {
        if (!Project::GetActive())
            return;
        const auto dir = Project::GetActiveProjectDirectory() / "UserSettings";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        YAML::Node root;
        try
        {
            if (std::filesystem::exists(dir / "Editor.yaml", ec))
                root = YAML::LoadFile((dir / "Editor.yaml").string());
        }
        catch (...) {}
        root["ScriptDebugMode"] = Scripting::ScriptDebugMode();
        YAML::Emitter out;
        out << root;
        std::ofstream(dir / "Editor.yaml", std::ios::trunc) << out.c_str() << "\n";
    }

    bool EditorLayer::BuildAssetBundles()
    {
        auto project = Project::GetActive();
        if (!project)
            return false;
        const std::string platform = project->GetConfig().TargetPlatform.empty() ? BuildPipeline::HostPlatform() : project->GetConfig().TargetPlatform;
        auto deps = [this](const std::filesystem::path& p) {
            return m_ContentBrowserPanel ? m_ContentBrowserPanel->CollectDependencies(p) : std::vector<std::filesystem::path>{};
        };
        const auto result = AssetBundleBuilder::Build(platform, deps);
        if (!result.Ok)
            CQ_CORE_ERROR("[AssetBundles] {0}", result.Error);
        return result.Ok;
    }

    void EditorLayer::DebugMenu()
    {
        SyncScriptDebugSetting();
        if (!ImGui::BeginMenu("Debug"))
            return;
        bool debugMode = Scripting::ScriptDebugMode();
        if (ImGui::MenuItem(ICON_FA_BUG "  Script Debugging (Debug Mode)", nullptr, &debugMode))
        {
            Scripting::ScriptDebugMode() = debugMode;
            SaveScriptDebugSetting();
            CQ_CORE_INFO("Code optimization: {0} (scripts recompile on the next Play)", debugMode ? "Debug" : "Release");
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Unity Debug Mode: C++, C, Rust, Zig and C# scripts compile without optimization and with full debug info,\n"
                              "so a debugger attached to the editor can stop in them. Release Mode runs them optimized.");
        if (ImGui::MenuItem(ICON_FA_GAUGE_HIGH "  Performance Report"))
            StartPerformanceReport();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Records 240 rendered frames (about 4 seconds at 60 FPS, 25 at 10 FPS; keep this window open, a minimized window renders nothing) and writes the average CPU and GPU time of every pass, the slowest frame and the slowest passes to PerformanceReport.txt in the project folder");
        if (ImGui::MenuItem(ICON_FA_GAUGE_HIGH "  Performance Experiments"))
            StartPerformanceExperiments();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Runs the scene with one setting changed at a time (post effects off, other anti-aliasing, SSAO at half resolution ...) and writes the GPU time of every step to PerformanceExperiments.txt in the project folder (about 25 seconds at 10 FPS, 6 at 60 FPS; keep this window open)");
        ImGui::Separator();
        auto& view = Scene::RuntimeDebug();
        ImGui::MenuItem("Visible Collision Shapes", nullptr, &view.CollisionShapes);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Draws every collider (3D and 2D) in the Game view while playing");
        ImGui::MenuItem("Visible Navigation", nullptr, &view.Navigation);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Draws the navigation mesh in the Game view while playing");
        ImGui::MenuItem("Visible Paths", nullptr, &view.Paths);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Draws the current path of every navigation agent (3D and 2D) in the Game view while playing");
        ImGui::Separator();
        if (ImGui::BeginMenu("Rendering"))
        {
            // A test setting: the menus and choice rules as if on another GPU (like Unreal's device profile preview)
            if (ImGui::BeginMenu("Simulate GPU"))
            {
                const std::string& current = AntiAliasing::GetSimulatedGPU();
                const std::string realLabel = "Off (" + AntiAliasing::GetRealCaps().Renderer + ")";
                if (ImGui::MenuItem(realLabel.c_str(), nullptr, current.empty()))
                    AntiAliasing::SetSimulatedGPU("off");
                ImGui::Separator();
                for (int i = 0; i < AntiAliasing::GetGPUPresetCount(); ++i)
                {
                    const auto& preset = AntiAliasing::GetGPUPreset(i);
                    const std::string label = std::string(preset.Renderer) + "##" + preset.Id;
                    if (ImGui::MenuItem(label.c_str(), nullptr, current == preset.Id))
                        AntiAliasing::SetSimulatedGPU(preset.Id);
                }
                ImGui::EndMenu();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("Test setting: the Anti-Aliasing and Upscaling menus and their rules act as if this computer had the selected GPU\n"
                                  "(greyed-out entries and reasons). The methods themselves are not simulated: what this GPU cannot run is drawn\n"
                                  "with its closest equivalent. Also: console r.SimulateGPU, command line --simulate-gpu=<preset>.");
            const bool running = UpscalerSelfTest::IsRunning();
            const std::string runLabel = running ? "Cancel Upscaler Self-Test (" + UpscalerSelfTest::GetStatus() + ")" : std::string("Run Upscaler Self-Test");
            if (ImGui::MenuItem(runLabel.c_str()))
            {
                if (running)
                    UpscalerSelfTest::Cancel();
                else
                {
                    const auto dir = Project::GetActive() ? Project::GetActiveProjectDirectory() / "Logs" : std::filesystem::path("Logs");
                    UpscalerSelfTest::Start(dir / "UpscalerSelfTest.txt");
                }
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("Runs every anti-aliasing method and upscaler this GPU can select for a few frames on the open scene and writes\n"
                                  "a report (passed / failed / fell back / not available with the reason) to the project's Logs folder.\n"
                                  "Someone with another GPU (RTX, Intel Arc, RX 7000) can run it (or the game with --upscaler-self-test) and send the report.");
            if (!running && !UpscalerSelfTest::GetLastReport().empty() && ImGui::MenuItem("Show Last Self-Test Report"))
                m_ShowSelfTestReport = true;
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }

    void EditorLayer::SelfTestReportWindow()
    {
        const bool running = UpscalerSelfTest::IsRunning();
        if (m_SelfTestWasRunning && !running && !UpscalerSelfTest::GetLastReport().empty())
            m_ShowSelfTestReport = true;
        m_SelfTestWasRunning = running;
        if (!m_ShowSelfTestReport)
            return;
        ImGui::SetNextWindowSize(ImVec2(900.0f, 560.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Upscaler Self-Test", &m_ShowSelfTestReport))
        {
            ImGui::TextUnformatted(UpscalerSelfTest::GetLastReportPath().string().c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("Copy Report"))
                ImGui::SetClipboardText(UpscalerSelfTest::GetLastReport().c_str());
            ImGui::Separator();
            ImGui::BeginChild("##selftest_text", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
            ImGui::TextUnformatted(UpscalerSelfTest::GetLastReport().c_str());
            ImGui::EndChild();
        }
        ImGui::End();
    }

    void EditorLayer::BuildMenu()
    {
        if (ImGui::BeginMenu("Build"))
        {
            const bool running = BuildPipeline::Get().IsRunning();
            if (ImGui::MenuItem(ICON_FA_BOXES_PACKING "  Build Settings...", "Ctrl+Shift+B"))
            {
                m_ShowBuildSettings = true;
                m_PendingFocusWindow = "###BuildSettings";
            }
            ImGui::Separator();
            if (ImGui::MenuItem(ICON_FA_HAMMER "  Build", nullptr, false, !running && m_BuildSettingsPanel))
            {
                m_ShowBuildSettings = true;
                std::string err;
                if (!m_BuildSettingsPanel->StartBuild(false, &err))
                    CQ_CORE_ERROR("Build: {0}", err);
            }
            if (ImGui::MenuItem(ICON_FA_BOX_ARCHIVE "  Build AssetBundles", nullptr, false, !running && Project::GetActive()))
                BuildAssetBundles();
            if (ImGui::MenuItem(ICON_FA_PLAY "  Build And Run", nullptr, false, !running && m_BuildSettingsPanel))
            {
                m_ShowBuildSettings = true;
                std::string err;
                if (!m_BuildSettingsPanel->StartBuild(true, &err))
                    CQ_CORE_ERROR("Build: {0}", err);
            }
            if (running)
            {
                ImGui::Separator();
                ImGui::TextDisabled("Building... %d%%", (int)(BuildPipeline::Get().GetProgress() * 100.0f));
            }
            ImGui::EndMenu();
        }
    }

    void EditorLayer::NewScene()
    {
        ClosePrefabMode(true);   // If Prefab Mode is open the prefab is saved first and we return to the scene
        m_ActiveScene = std::make_shared<Scene>();
        m_EditorScene = m_ActiveScene;
        m_CurrentScenePath.clear();
        
        // Update the panels; the selection belonging to the previous scene is dropped
        RefreshAllPanels();
        SelectEntityEverywhere({});

        CQ_CORE_INFO("New scene created");
    }

    void EditorLayer::OpenScene()
    {
        nfdu8char_t* outPath = nullptr;
        nfdfilteritem_t filters[1] = { { "Scene Files", "cqscene" } };
        nfdresult_t result = NFD_OpenDialogU8(&outPath, filters, 1, nullptr);
        if (result == NFD_OKAY)
        {
            std::filesystem::path path = outPath;
            NFD_FreePathU8(outPath);
            RequestOpenScene(path);
        }
    }

    bool EditorLayer::OpenScene(const std::filesystem::path& path)
    {
        ClosePrefabMode(true);   // If Prefab Mode is open the prefab is saved first and we return to the scene (so the scene is not lost)
        if (!std::filesystem::exists(path))
        {
            CQ_CORE_ERROR("Scene not found: {0}", path.string());
            return false;
        }

        // If the scene changes during play, stop first
        if (!EditorState::Get().IsEditing())
            OnStopButtonPressed();

        auto scene = std::make_shared<Scene>();
        SceneSerializer serializer(scene);
        if (m_ViewportPanel)
            serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
        if (!serializer.Deserialize(path.string()))
        {
            CQ_CORE_ERROR("Failed to open scene: {0}", path.string());
            return false;
        }

        m_ActiveScene = scene;
        m_EditorScene = m_ActiveScene;
        m_CurrentScenePath = path;
        m_AutoSaveTimer = 0.0f;
        if (m_ViewportPanel)
            m_ViewportPanel->GetPostProcessStack().ResetHistory();
        EditorState::Get().ClearSelection();
        RefreshAllPanels();
        SelectEntityEverywhere({});
        CQ_CORE_INFO("Scene opened: {0}", path.string());
        CheckRecoverySnapshot(path);
        return true;
    }

    // ---------------------------------------------------------------- 218: Prefab Mode (Unity)
    // Double-clicking a prefab sets the scene aside and opens the prefab in an empty stage scene (with the scene's light / sky settings). A
    // path bar above the Hierarchy: back (return to the scene), the prefab name, Auto Save, Save. With Auto Save on every change is written
    // into the prefab file within half a second; with it off you are asked on exit. The undo history is separate from the scene's. On exit
    // the copies in the scene with no difference from the prefab are refreshed with the new prefab (the position / name are kept); copies
    // that differ (with overrides) stay as they are
    namespace
    {
        std::string ReadWholeFile(const std::filesystem::path& p)
        {
            std::ifstream in(p, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }
        std::filesystem::path StageTempFile()
        {
            static const std::string id = std::to_string((uint64_t)(uintptr_t)&id ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count());
            return std::filesystem::temp_directory_path() / ("cq_prefab_stage_" + id + ".cqprefab");
        }
    }

    // 199: turn a canvas in the scene into a UI Widget file: the file is written, and in place of the canvas an entity with the same
    // name and a UI Widget component stays (undoable). The scripts still find the elements by name at game start
    bool EditorLayer::ConvertCanvasToWidget(Entity canvas, const std::string& file)
    {
        if (!m_ActiveScene || !canvas || !canvas.HasComponent<CanvasComponent>())
            return false;
        const std::filesystem::path project = Project::GetActiveProjectDirectory();
        std::filesystem::path path = file.empty() ? project / "Assets" / "UI" / (canvas.GetComponent<TagComponent>().Tag + UIWidgets::Extension) : std::filesystem::path(file);
        if (path.is_relative())
            path = project / path;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        const std::string before = SceneSnapshotCommand::Capture(m_ActiveScene);
        if (!UIWidgets::SaveCanvas(canvas, path))
            return false;
        const std::string name = canvas.GetComponent<TagComponent>().Tag;
        Entity parent = canvas.GetParent();
        if (m_UIEditorPanel && m_UIEditorPanel->GetCanvas() == (uint64_t)canvas.GetComponent<IDComponent>().ID)
            m_UIEditorPanel->Close();
        EditorState::Get().ClearSelection();
        m_ActiveScene->DestroyEntity(canvas);
        Entity host = m_ActiveScene->CreateEntity(name);
        if (parent)
            host.SetParent(parent);
        host.AddComponent<UIWidgetComponent>().Widget = std::filesystem::relative(path, project, ec).generic_string();
        UndoRedoManager::Get().Execute(std::make_shared<SceneSnapshotCommand>(m_ActiveScene, before, SceneSnapshotCommand::Capture(m_ActiveScene),
                                                                              "Save Canvas as UI Widget", [this]() { RefreshAllPanels(); }));
        SelectEntityEverywhere(host);
        CQ_CORE_INFO("[UI Widget] {0} -> {1}", name, path.string());
        return true;
    }

    // 199: a UI Widget file: the Prefab Mode stage (the Hierarchy shows the widget's tree) + the UI Editor on the
    // root canvas
    bool EditorLayer::OpenWidget(const std::filesystem::path& path)
    {
        if (!OpenPrefabMode(path))
            return false;
        if (m_UIEditorPanel && m_ActiveScene)
            if (Entity root = m_ActiveScene->FindEntityByUUID(m_PrefabStage.RootID))
            {
                m_UIEditorPanel->Open(root);
                SelectEntityEverywhere(root);
            }
        return true;
    }

    bool EditorLayer::OpenPrefabMode(const std::filesystem::path& path)
    {
        // 295: it opens while the game runs too (like Unity's Prefab Mode in Play Mode, Unreal's Widget Blueprint editor during PIE): the
        // game goes on in the Game view, and the Viewport / Hierarchy / Inspector / UI Editor show the prefab. It used to say "Stop Play
        // mode before opening a prefab." and not open (clicking a widget during play opened nothing in the UI Editor)
        const bool playing = !EditorState::Get().IsEditing();
        if (m_PrefabStage.Active)
        {
            if (m_PrefabStage.Path == path)
                return true;
            ClosePrefabMode(true);
        }
        auto stage = std::make_shared<Scene>();
        if (m_ActiveScene)
            stage->GetRenderSettings() = m_ActiveScene->GetRenderSettings();
        // UI Widget: the elements open with their IDs in the file and are saved that way (so the references
        // in the scene do not break)
        const bool widget = path.extension() == UIWidgets::Extension;
        Entity root = widget ? PrefabSerializer::Instantiate(*stage, path.string(), {}, nullptr, true) : PrefabSerializer::Deserialize(stage, path);
        if (!root)
        {
            CQ_CORE_ERROR("Prefab Mode: cannot open {0}", path.string());
            return false;
        }
        PrefabStage& s = m_PrefabStage;
        s = PrefabStage{};
        s.Active = true;
        s.Path = path;
        s.SavedScene = m_ActiveScene;
        s.SavedEditorScene = m_EditorScene;
        s.SavedScenePath = m_CurrentScenePath;
        s.RootID = (uint64_t)root.GetComponent<IDComponent>().ID;
        // The comparison baseline is not the file's raw text but the text rewritten the way the opened stage will be saved (308): if
        // the file was written by another tool (the samples' gen_levels.py writes strings in quotes) the raw text always came out
        // different, and Auto Save resaved a widget / prefab that was only opened and never changed (opening the sample files in the
        // repository changed them)
        {
            const std::filesystem::path tmp = StageTempFile();
            AssetGuid::ScopedNoCreate noIds;   // a temporary write: creates no .meta
            s.SavedText = PrefabSerializer::Serialize(root, tmp, widget) ? ReadWholeFile(tmp) : ReadWholeFile(path);
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
        }
        // The copies in the scene with no difference from the prefab (to be refreshed on exit). During play: those in the edited
        // scene (as in Unity the copies in the running game do not change, after Stop the scene shows the new prefab)
        if (m_EditorScene)
        {
            const std::string rel = PrefabSerializer::ToProjectPath(path);
            m_EditorScene->m_Registry.view<PrefabInstanceComponent, IDComponent>().each([&](auto e, PrefabInstanceComponent& pi, IDComponent& id) {
                if (pi.Prefab != rel && PrefabSerializer::Resolve(pi.Prefab) != path)
                    return;
                Entity inst{ e, m_EditorScene.get() };
                if (PrefabSerializer::FindInstanceRoot(inst) == inst && !PrefabSerializer::HasOverrides(inst))
                    s.CleanInstances.push_back((uint64_t)id.ID);
            });
        }
        if (m_ViewportPanel)
        {
            auto& cam = m_ViewportPanel->GetEditorCamera();
            s.SavedFocal = cam.GetFocalPoint();
            s.SavedDistance = cam.GetDistance();
            s.SavedPitch = cam.GetPitch();
            s.SavedYaw = cam.GetYaw();
        }
        UndoRedoManager::Get().SwapStacks(s.SavedUndo, s.SavedRedo);
        m_ActiveScene = stage;
        // The scene edited during play does not change (Stop returns to it); the game's scene keeps running in the Game
        // view
        if (!playing)
            m_EditorScene = stage;
        m_CurrentScenePath.clear();
        RefreshAllPanels();
        stage->UpdateWorldTransforms();
        SelectEntityEverywhere(root);
        if (m_ViewportPanel)
            m_ViewportPanel->FrameSelected();
        HierarchyPanel::s_DrawStageHeader = [this]() { DrawPrefabStageHeader(); };
        CQ_CORE_INFO("Prefab Mode: {0}", path.string());
        return true;
    }

    bool EditorLayer::SavePrefabStage()
    {
        PrefabStage& s = m_PrefabStage;
        if (!s.Active || !m_ActiveScene)
            return false;
        Entity root = m_ActiveScene->FindEntityByUUID(s.RootID);
        if (!root)
        {
            CQ_CORE_ERROR("Prefab Mode: the prefab root was deleted; nothing saved");
            return false;
        }
        if (!PrefabSerializer::Serialize(root, s.Path, s.Path.extension() == UIWidgets::Extension))
            return false;
        PrefabSerializer::ClearCache();
        s.SavedText = ReadWholeFile(s.Path);
        s.Dirty = false;
        ++s.Saves;
        return true;
    }

    void EditorLayer::UpdatePrefabStage(float dt)
    {
        PrefabStage& s = m_PrefabStage;
        if (!s.Active || !m_ActiveScene)
            return;
        s.CheckTimer += dt;
        if (s.CheckTimer < 0.5f)
            return;
        s.CheckTimer = 0.0f;
        // Change: does the stage's current state differ from the file (any kind of edit: Inspector, gizmo, adding /
        // deleting)
        Entity root = m_ActiveScene->FindEntityByUUID(s.RootID);
        if (!root)
            return;
        const std::filesystem::path tmp = StageTempFile();
        // The same as the saved format (UI Widget elements are written with their IDs): written without IDs it came out different from
        // the saved file at every check, and the widget was resaved every half second while open (308)
        bool serialized = false;
        {
            AssetGuid::ScopedNoCreate noIds;   // a temporary write: creates no .meta
            serialized = PrefabSerializer::Serialize(root, tmp, s.Path.extension() == UIWidgets::Extension);
        }
        if (!serialized)
            return;
        const std::string now = ReadWholeFile(tmp);
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        s.Dirty = now != s.SavedText;
        if (s.Dirty && s.AutoSave)
            SavePrefabStage();
    }

    void EditorLayer::ClosePrefabMode(bool save)
    {
        PrefabStage& s = m_PrefabStage;
        if (!s.Active)
            return;
        if (save)
        {
            UpdatePrefabStage(1.0f);   // detect the last changes too
            if (s.Dirty)
                SavePrefabStage();
        }
        PrefabSerializer::ClearCache();
        UndoRedoManager::Get().SwapStacks(s.SavedUndo, s.SavedRedo);
        EditorState::Get().ClearSelection();
        m_ActiveScene = s.SavedScene;
        m_EditorScene = s.SavedEditorScene ? s.SavedEditorScene : s.SavedScene;
        m_CurrentScenePath = s.SavedScenePath;
        HierarchyPanel::s_DrawStageHeader = nullptr;
        // The unchanged copies in the edited scene with the new prefab (not those in the running game during
        // play)
        int refreshed = 0;
        if (m_EditorScene && save)
            for (uint64_t id : s.CleanInstances)
                if (Entity inst = m_EditorScene->FindEntityByUUID(id))
                    if (PrefabSerializer::RevertInstance(inst))
                        ++refreshed;
        RefreshAllPanels();
        if (m_ViewportPanel)
        {
            auto& cam = m_ViewportPanel->GetEditorCamera();
            cam.SetFocalPoint(s.SavedFocal);
            cam.SetDistance(s.SavedDistance);
            cam.SetPitch(s.SavedPitch);
            cam.SetYaw(s.SavedYaw);
        }
        CQ_CORE_INFO("Prefab Mode closed ({0}); {1} scene instance(s) updated", s.Path.filename().string(), refreshed);
        s = PrefabStage{};
    }

    void EditorLayer::DrawPrefabStageHeader()
    {
        PrefabStage& s = m_PrefabStage;
        if (!s.Active)
            return;
        // Unity's path bar: a back arrow, scene > prefab name; Auto Save and (while off) Save on
        // the right
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const float h = ImGui::GetFrameHeight() + 6.0f;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(start.x - 8.0f, start.y - 2.0f), ImVec2(start.x + ImGui::GetContentRegionAvail().x + 8.0f, start.y + h),
                                                  IM_COL32(40, 70, 120, 255));
        ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + 1.0f));
        if (ImGui::SmallButton(ICON_FA_ARROW_LEFT "##prefabback"))
        {
            if (s.Dirty && !s.AutoSave)
                s.ConfirmExit = true;
            else
                ClosePrefabMode(true);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ImGui::SetTooltip("Back to the scene");
        if (!s.Active)
            return;
        ImGui::SameLine();
        const std::string scene = s.SavedScenePath.empty() ? std::string("Scene") : s.SavedScenePath.stem().string();
        ImGui::TextDisabled("%s  " ICON_FA_CHEVRON_RIGHT, scene.c_str());
        ImGui::SameLine();
        ImGui::Text(ICON_FA_CUBES_STACKED "  %s%s", s.Path.stem().string().c_str(), s.Dirty ? " *" : "");
        const float right = ImGui::GetWindowContentRegionMax().x + ImGui::GetWindowPos().x;
        const float saveW = s.AutoSave ? 0.0f : ImGui::CalcTextSize("Save").x + 16.0f;
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetCursorScreenPos(ImVec2(right - saveW - ImGui::CalcTextSize("Auto Save").x - ImGui::GetFrameHeight() - 14.0f, start.y + 1.0f));
        ImGui::Checkbox("Auto Save", &s.AutoSave);
        if (!s.AutoSave)
        {
            ImGui::SameLine();
            ImGui::BeginDisabled(!s.Dirty);
            if (ImGui::SmallButton("Save"))
                SavePrefabStage();
            ImGui::EndDisabled();
        }
        ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + h + 2.0f));
        if (s.ConfirmExit)
        {
            ImGui::OpenPopup("##PrefabUnsaved");
            s.ConfirmExit = false;
        }
        if (ImGui::BeginPopupModal("##PrefabUnsaved", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar))
        {
            ImGui::Text("Prefab '%s' has unsaved changes.", s.Path.stem().string().c_str());
            if (ImGui::Button("Save")) { ImGui::CloseCurrentPopup(); ClosePrefabMode(true); }
            ImGui::SameLine();
            if (ImGui::Button("Discard")) { ImGui::CloseCurrentPopup(); ClosePrefabMode(false); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void EditorLayer::SaveScene()
    {
        // In Prefab Mode Ctrl+S saves the prefab (Unity)
        if (m_PrefabStage.Active)
        {
            SavePrefabStage();
            return;
        }
        // In play mode the scene copy runs: saving would write the runtime state into the scene file (blocked as in Unity)
        if (!EditorState::Get().IsEditing())
        {
            CQ_CORE_WARN("Stop Play mode before saving the scene (changes made while playing are not saved).");
            return;
        }
        // The Animation window preview: the original values are written into the file, the preview
        // goes on afterwards
        struct PreviewGuard
        {
            AnimationWindow* W;
            explicit PreviewGuard(AnimationWindow* w) : W(w) { if (W) W->BeginSceneSave(); }
            ~PreviewGuard() { if (W) W->EndSceneSave(); }
        } previewGuard(m_AnimationWindow.get());
        if (m_CurrentScenePath.empty())
        {
            SaveSceneAs();
        }
        else
        {
            // A saved scene: the navigation mesh cache is updated (no baking hitch on the next Play)
            NavAgents::Prebake(*m_EditorScene);
            SceneSerializer serializer(m_EditorScene);
            
            // Give the Viewport camera to the serializer
            if (m_ViewportPanel)
            {
                serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
            }
            
            serializer.Serialize(m_CurrentScenePath);
            CaptureSceneBaseline();
            RemoveRecoverySnapshot(m_CurrentScenePath);
            m_AutoSaveTimer = 0.0f;
            CQ_CORE_INFO("Scene saved: {0}", m_CurrentScenePath.string());
            WriteThumbnail();
        }
    }

    std::filesystem::path EditorLayer::GetRecoveryPath(const std::filesystem::path& scenePath) const
    {
        auto projectDir = Project::GetActiveProjectDirectory();
        if (projectDir.empty() || scenePath.empty())
            return {};
        // So scenes with the same name do not clash: the relative path folders are joined with '_'
        std::error_code ec;
        std::filesystem::path rel = std::filesystem::relative(scenePath, projectDir, ec);
        std::string key = ec || rel.empty() ? scenePath.filename().string() : rel.generic_string();
        for (char& c : key)
            if (c == '/' || c == '\\' || c == ':') c = '_';
        return projectDir / "Library" / "Recovery" / key;
    }

    void EditorLayer::WriteRecoverySnapshot()
    {
        if (!m_EditorScene || m_CurrentScenePath.empty())
            return;
        const auto recovery = GetRecoveryPath(m_CurrentScenePath);
        if (recovery.empty())
            return;
        std::error_code ec;
        std::filesystem::create_directories(recovery.parent_path(), ec);
        SceneSerializer serializer(m_EditorScene);
        if (m_ViewportPanel)
            serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
        serializer.Serialize(recovery.string());
        // Do not keep a copy if there are no unsaved changes
        auto read = [](const std::filesystem::path& p) {
            std::ifstream f(p, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        };
        if (read(recovery) == read(m_CurrentScenePath))
            std::filesystem::remove(recovery, ec);
        else
            CQ_CORE_INFO("Auto-save: unsaved changes of {0} written to {1}", m_CurrentScenePath.filename().string(), recovery.string());
    }

    void EditorLayer::RemoveRecoverySnapshot(const std::filesystem::path& scenePath)
    {
        const auto recovery = GetRecoveryPath(scenePath);
        std::error_code ec;
        if (!recovery.empty())
            std::filesystem::remove(recovery, ec);
    }

    // Write the objects of the additively opened scene into its own .cqscene file (the environment
    // settings stay as in the file)
    bool EditorLayer::SaveStreamedLevel(Entity root)
    {
        if (!root || !root.HasComponent<StreamedLevelComponent>())
            return false;
        const std::string file = SceneSerializer::ResolveAssetPath(root.GetComponent<StreamedLevelComponent>().Source);
        auto temp = std::make_shared<Scene>();
        {
            SceneSerializer loader(temp);
            if (!loader.Deserialize(file))
            {
                CQ_CORE_ERROR("Save Level: cannot read {0}", file);
                return false;
            }
        }
        temp->m_Registry.clear();
        std::unordered_map<uint64_t, uint64_t> uuidMap;
        std::vector<Entity> copies;
        for (Entity child : root.GetChildren())
            copies.push_back(temp->DuplicateEntityTree(child, "", Entity{}, &uuidMap));
        for (Entity c : copies)
            temp->RemapEntityReferences(c, uuidMap);
        temp->UpdateWorldTransforms();
        SceneSerializer(temp).Serialize(file);
        LevelStreaming::ClearCache();
        CQ_CORE_INFO("Saved level {0} ({1} root objects)", file, copies.size());
        return true;
    }

    namespace
    {
        // The text of the scene file to compare: the scene view camera is skipped, the Hierarchy pairs are sorted by parent
        std::string NormalizeSceneFile(const std::filesystem::path& p)
        {
            std::ifstream f(p, std::ios::binary);
            std::string out, line;
            bool skipping = false, hierarchy = false;
            // The Hierarchy section: the (child, parent) pairs are sorted by parent (keeping the sibling order); old files
            // wrote the pairs in hash table order, so an order difference with the same relations must not count as a
            // change
            std::vector<std::pair<std::string, std::string>> pairs;   // (parent, child)
            auto flushPairs = [&]() {
                std::stable_sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                for (const auto& [parent, child] : pairs)
                    out += "  - Child: " + child + "\n    Parent: " + parent + "\n";
                pairs.clear();
            };
            std::string pendingChild;
            while (std::getline(f, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (!line.empty() && line[0] != ' ' && line[0] != '\t' && line[0] != '-')
                {
                    if (hierarchy)
                        flushPairs();
                    // The scene view camera does not count as a change; the asset ID table (394) is derived from the references (when
                    // a referenced asset is deleted its row drops, the scene must not count as dirty)
                    skipping = line.rfind("EditorCamera:", 0) == 0 || line.rfind("AssetIds:", 0) == 0;
                    hierarchy = line.rfind("Hierarchy:", 0) == 0;
                }
                if (skipping)
                    continue;
                if (hierarchy)
                {
                    if (const size_t c = line.find("- Child: "); c != std::string::npos)
                        pendingChild = line.substr(c + 9);
                    else if (const size_t q = line.find("Parent: "); q != std::string::npos)
                        pairs.push_back({ line.substr(q + 8), pendingChild });
                    else
                        out += line + "\n";
                    continue;
                }
                out += line + "\n";
            }
            if (hierarchy)
                flushPairs();
            return out;
        }
    }

    std::string EditorLayer::NormalizedSceneText()
    {
        std::error_code ec;
        const auto projectDir = Project::GetActiveProjectDirectory();
        const std::filesystem::path probe = (projectDir.empty() ? std::filesystem::temp_directory_path(ec) : projectDir / "Library") / ".unsaved_check.cqscene";
        std::filesystem::create_directories(probe.parent_path(), ec);
        // In play mode too the editor scene is compared (not the game copy). A temporary write: creates no IDs (.meta) for assets
        SceneSerializer serializer(m_EditorScene);
        {
            AssetGuid::ScopedNoCreate noIds;
            serializer.Serialize(probe);
        }
        std::string text = NormalizeSceneFile(probe);
        std::filesystem::remove(probe, ec);
        return text;
    }

    void EditorLayer::CaptureSceneBaseline()
    {
        m_BaselineScene = m_EditorScene.get();
        m_BaselinePath = m_CurrentScenePath;
        m_SceneBaselineDelay = 0;
        m_SceneBaseline = (m_EditorScene && !m_CurrentScenePath.empty()) ? NormalizedSceneText() : std::string();
    }

    bool EditorLayer::HasUnsavedChanges()
    {
        if (!m_EditorScene)
            return false;
        // An untitled scene: only if the user edited something
        if (m_CurrentScenePath.empty())
            return UndoRedoManager::Get().CanUndo();
        std::error_code ec;
        if (!std::filesystem::exists(m_CurrentScenePath, ec))
            return true;
        // The scene was just opened: the baseline will be taken within a few frames, no edit can
        // happen meanwhile
        if (m_SceneBaselineDelay > 0)
            return false;
        // The comparison is made with the scene at opening / at the last save, not with the file on disk: new fields missing from
        // a file written by an old version, automatically migrated old components (Model -> Mesh Renderer) and a different order
        // of script fields produced a difference even with nothing changed, and the "Don't Save" question came on exit
        const std::string now = NormalizedSceneText();
        return now != (m_SceneBaseline.empty() ? NormalizeSceneFile(m_CurrentScenePath) : m_SceneBaseline);
    }

    void EditorLayer::RequestNewScene()
    {
        // Unity File > New Scene: the template picker window (directly the built-in Basic in
        // automation)
        if (Automation::IsActive())
        {
            CreateNewScene("builtin:basic");
            return;
        }
        m_OpenNewSceneDialog = true;
    }

    void EditorLayer::ConfirmNewScene(const std::string& choice)
    {
        if (!Automation::IsActive() && HasUnsavedChanges())
        {
            m_PendingNewSceneChoice = choice;
            m_PendingAction = PendingSceneAction::NewScene;
            m_OpenUnsavedPopup = true;
            return;
        }
        CreateNewScene(choice);
    }

    bool EditorLayer::CreateNewScene(const std::string& choice)
    {
        if (!EditorState::Get().IsEditing())
            OnStopButtonPressed();
        if (choice == "builtin:empty")
        {
            NewScene();
            return true;
        }
        if (choice.rfind("builtin:", 0) == 0)
        {
            NewScene();
            ApplyNewSceneTemplate();
            return true;
        }
        // A project template: a copy of the template scene, untitled (Save As on the first save)
        SceneTemplates::SceneTemplate t;
        const std::filesystem::path scenePath = SceneTemplates::Load(choice, t) ? SceneTemplates::Resolve(t.ScenePath) : std::filesystem::path();
        std::error_code ec;
        if (scenePath.empty() || !std::filesystem::exists(scenePath, ec))
        {
            CQ_CORE_ERROR("Scene template '{0}' has no valid scene; created a Basic scene instead.", choice);
            NewScene();
            ApplyNewSceneTemplate();
            return false;
        }
        auto scene = std::make_shared<Scene>();
        SceneSerializer serializer(scene);
        if (m_ViewportPanel)
            serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
        if (!serializer.Deserialize(scenePath.string()))
        {
            CQ_CORE_ERROR("Scene template scene could not be loaded: {0}", scenePath.string());
            return false;
        }
        m_ActiveScene = scene;
        m_EditorScene = m_ActiveScene;
        m_CurrentScenePath.clear();
        EditorState::Get().ClearSelection();
        RefreshAllPanels();
        SelectEntityEverywhere({});
        CQ_CORE_INFO("New scene from template '{0}'", t.Name);
        return true;
    }

    // The EditorState::ShowMessage message (warning windows like Unity's "Can't add script")
    void EditorLayer::DrawMessagePopup()
    {
        static std::string s_Title, s_Text;
        if (std::string title, text; EditorState::Get().TakeMessage(title, text))
        {
            s_Title = title;
            s_Text = text;
            ImGui::OpenPopup("###EditorMessage");
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(460.0f, 0.0f), ImGuiCond_Always);
        if (!ImGui::BeginPopupModal((s_Title + "###EditorMessage").c_str(), nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
            return;
        ImGui::TextColored(UI::Colors::Warning, ICON_FA_TRIANGLE_EXCLAMATION);
        ImGui::SameLine();
        ImGui::TextWrapped("%s", s_Text.c_str());
        ImGui::Spacing();
        ImGui::SetCursorPosX(ImGui::GetWindowSize().x - 110.0f);
        if (ImGui::Button("OK", ImVec2(100.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    void EditorLayer::DrawNewSceneDialog()
    {
        struct Item { std::string Choice, Title, Description, Thumb; bool Pinned = false; bool BuiltIn = false; };
        static std::vector<Item> items;
        static std::map<std::string, std::shared_ptr<Texture2D>>* thumbs = new std::map<std::string, std::shared_ptr<Texture2D>>();
        if (m_OpenNewSceneDialog)
        {
            m_OpenNewSceneDialog = false;
            items.clear();
            items.push_back({ "builtin:basic", "Basic (Built-in)", "A scene with a Main Camera and a Directional Light (2D projects: an orthographic camera).", "", false, true });
            items.push_back({ "builtin:empty", "Empty (Built-in)", "A completely empty scene.", "", false, true });
            for (const auto& f : SceneTemplates::FindAll())
            {
                SceneTemplates::SceneTemplate t;
                if (SceneTemplates::Load(f, t))
                    items.push_back({ f.string(), t.Name, t.Description, SceneTemplates::Resolve(t.ThumbnailPath).string(), t.Pinned, false });
            }
            std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.Pinned && !b.Pinned; });
            if (std::none_of(items.begin(), items.end(), [this](const Item& i) { return i.Choice == m_NewSceneChoice; }))
                m_NewSceneChoice = "builtin:basic";
            ImGui::OpenPopup("New Scene");
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(760.0f, 460.0f), ImGuiCond_Appearing);
        if (!ImGui::BeginPopupModal("New Scene", nullptr, ImGuiWindowFlags_NoSavedSettings))
            return;
        const float footer = ImGui::GetFrameHeightWithSpacing() + 8.0f;
        ImGui::BeginChild("##templates", ImVec2(260.0f, -footer), ImGuiChildFlags_Borders);
        ImGui::TextDisabled("Scene Templates in Project");
        ImGui::Separator();
        const Item* selected = nullptr;
        bool create = false;
        for (const auto& it : items)
        {
            const bool sel = it.Choice == m_NewSceneChoice;
            std::string label = std::string(it.Pinned ? ICON_FA_THUMBTACK "  " : ICON_FA_CLAPPERBOARD "  ") + it.Title + "##" + it.Choice;
            if (ImGui::Selectable(label.c_str(), sel, ImGuiSelectableFlags_AllowDoubleClick))
            {
                m_NewSceneChoice = it.Choice;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    create = true;
            }
            if (it.Choice == m_NewSceneChoice)
                selected = &it;
        }
        if (items.size() == 2)
        {
            ImGui::Spacing();
            ImGui::TextWrapped("Create > Scene Template in the Content Browser (or right-click a scene > Create Scene Template From Scene) to add your own.");
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##details", ImVec2(0.0f, -footer), ImGuiChildFlags_Borders);
        if (selected)
        {
            std::error_code ec;
            if (!selected->Thumb.empty() && std::filesystem::exists(selected->Thumb, ec))
            {
                auto& tex = (*thumbs)[selected->Thumb];
                if (!tex)
                    tex = Texture2D::Create(selected->Thumb);
                if (tex && tex->GetRendererID() && tex->GetWidth() > 0)
                {
                    const float w = ImGui::GetContentRegionAvail().x;
                    const float h = std::min(w * (float)tex->GetHeight() / (float)tex->GetWidth(), 260.0f);
                    ImGui::Image((ImTextureID)(uintptr_t)tex->GetRendererID(), ImVec2(h * (float)tex->GetWidth() / (float)tex->GetHeight(), h),
                                 ImVec2(0, 1), ImVec2(1, 0));
                }
            }
            else
            {
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 200.0f), IM_COL32(40, 42, 48, 255), 4.0f);
                ImGui::SetCursorScreenPos(ImVec2(p.x + w * 0.5f - 20.0f, p.y + 80.0f));
                ImGui::SetWindowFontScale(2.5f);
                ImGui::TextDisabled(ICON_FA_CLAPPERBOARD);
                ImGui::SetWindowFontScale(1.0f);
                ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 208.0f));
            }
            ImGui::Spacing();
            ImGui::TextUnformatted(selected->Title.c_str());
            ImGui::Separator();
            ImGui::TextWrapped("%s", selected->Description.empty() ? "No description." : selected->Description.c_str());
            if (!selected->BuiltIn)
            {
                ImGui::Spacing();
                ImGui::TextDisabled("%s", SceneTemplates::ToProjectRelative(selected->Choice).c_str());
            }
        }
        ImGui::EndChild();
        ImGui::Spacing();
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 2.0f * 120.0f - 2.0f * ImGui::GetStyle().ItemSpacing.x - 8.0f);
        if (ImGui::Button("Create", ImVec2(120, 0)) || create || (ImGui::IsKeyPressed(ImGuiKey_Enter) && !ImGui::GetIO().WantTextInput))
        {
            const std::string choice = m_NewSceneChoice;
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            ConfirmNewScene(choice);
            return;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // Project Settings > Editor / Graphics: the new scene template (Unity: Main Camera + Directional
    // Light)
    void EditorLayer::ApplyNewSceneTemplate()
    {
        if (!m_ActiveScene)
            return;
        const auto& editor = ProjectSettings::Editor();
        const auto& graphics = ProjectSettings::Graphics();
        const bool is2D = editor.DefaultBehaviorMode == 1;
        auto& rs = m_ActiveScene->GetRenderSettings();
        rs.Post.Tonemap = (Tonemapper)std::clamp(graphics.DefaultTonemapper, 0, 4);
        rs.Environment.Sky = graphics.DefaultSky == 1 ? SkyMode::SolidColor : SkyMode::Auto;
        if (editor.NewSceneWithCameraAndLight)
        {
            Entity camera = m_ActiveScene->CreateEntity("Main Camera");
            auto& cc = camera.AddComponent<CameraComponent>();
            cc.Primary = true;
            camera.AddComponent<AudioListenerComponent>();
            auto& tc = camera.GetComponent<TransformComponent>();
            if (is2D)
            {
                cc.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
                cc.Camera.SetOrthographicSize(10.0f);
                tc.Position = { 0.0f, 0.0f, 0.0f };
            }
            else
            {
                tc.Position = { 0.0f, 1.0f, 10.0f };
                Entity light = m_ActiveScene->CreateEntity("Directional Light");
                auto& dl = light.AddComponent<DirectionalLightComponent>();
                dl.Direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.35f));
                dl.Intensity = 1.0f;
                light.GetComponent<TransformComponent>().Position = { 0.0f, 3.0f, 0.0f };
            }
        }
        if (m_ViewportPanel)
            m_ViewportPanel->GetEditorCamera().SetCameraMode(is2D ? EditorCameraMode::Orthographic2D : EditorCameraMode::Perspective3D);
        RefreshAllPanels();
    }

    void EditorLayer::RequestOpenScene(const std::filesystem::path& path)
    {
        if (!Automation::IsActive() && path != m_CurrentScenePath && HasUnsavedChanges())
        {
            m_PendingAction = PendingSceneAction::OpenScene;
            m_PendingOpenScene = path;
            m_OpenUnsavedPopup = true;
            return;
        }
        OpenScene(path);
    }

    bool EditorLayer::OnCloseRequested()
    {
        // Closing while Prefab Mode is open: the prefab is saved, we return to the scene; then the scene's unsaved changes are
        // asked about
        ClosePrefabMode(true);
        if (m_CloseConfirmed || (Automation::IsActive() && !m_AutomationClosePrompt) || !HasUnsavedChanges())
            return true;
        // 283: if the window's close button is pressed again while the save question is open, it closes without saving as if
        // "Don't Save" were chosen
        if (m_PendingAction == PendingSceneAction::Close)
        {
            if (!m_CurrentScenePath.empty())
                RemoveRecoverySnapshot(m_CurrentScenePath);
            m_PendingAction = PendingSceneAction::None;
            m_CloseConfirmed = true;
            return true;
        }
        m_PendingAction = PendingSceneAction::Close;
        m_OpenUnsavedPopup = true;
        return false;
    }

    void EditorLayer::DrawUnsavedChangesPopup()
    {
        if (m_OpenUnsavedPopup)
        {
            ImGui::OpenPopup("Unsaved Changes");
            m_OpenUnsavedPopup = false;
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (!ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;
        const std::string name = m_CurrentScenePath.empty() ? std::string("Untitled") : m_CurrentScenePath.filename().string();
        ImGui::Text("Do you want to save the changes you made to %s?", name.c_str());
        ImGui::TextDisabled("Your changes will be lost if you don't save them.");
        ImGui::Spacing();

        auto proceed = [this]() {
            const PendingSceneAction action = m_PendingAction;
            const std::filesystem::path pending = m_PendingOpenScene;
            m_PendingAction = PendingSceneAction::None;
            m_PendingOpenScene.clear();
            if (action == PendingSceneAction::Close)
            {
                m_CloseConfirmed = true;
                Application::Get().Close(true);
                return;
            }
            if (!EditorState::Get().IsEditing())
                OnStopButtonPressed();
            if (action == PendingSceneAction::NewScene)
                CreateNewScene(m_PendingNewSceneChoice);
            else if (action == PendingSceneAction::OpenScene)
                OpenScene(pending);
        };

        if (ImGui::Button("Save", ImVec2(120, 0)))
        {
            if (!EditorState::Get().IsEditing())
                OnStopButtonPressed();
            SaveScene();
            // Do not go on if "Save As" was cancelled
            if (!HasUnsavedChanges())
                proceed();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Don't Save", ImVec2(120, 0)))
        {
            if (!m_CurrentScenePath.empty())
                RemoveRecoverySnapshot(m_CurrentScenePath);
            proceed();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            m_PendingAction = PendingSceneAction::None;
            m_PendingOpenScene.clear();
            Application::SetRelaunch({});   // 303: the shutdown was cancelled, and so is the switch to another project
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    void EditorLayer::CheckRecoverySnapshot(const std::filesystem::path& scenePath)
    {
        const auto recovery = GetRecoveryPath(scenePath);
        std::error_code ec;
        if (recovery.empty() || !std::filesystem::exists(recovery, ec))
            return;
        // Only copies newer than the scene file (the previous session crashed without saving)
        auto recoveryTime = std::filesystem::last_write_time(recovery, ec);
        auto sceneTime = std::filesystem::last_write_time(scenePath, ec);
        if (ec || recoveryTime <= sceneTime)
        {
            std::filesystem::remove(recovery, ec);
            return;
        }
        m_RecoveryCandidate = recovery;
        m_OpenRecoveryPopup = true;
        CQ_CORE_WARN("Unsaved changes from a previous session were found for {0}", scenePath.filename().string());
    }

    void EditorLayer::DrawRecoveryPopup()
    {
        if (m_OpenRecoveryPopup)
        {
            ImGui::OpenPopup("Recover Unsaved Changes");
            m_OpenRecoveryPopup = false;
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal("Recover Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("The editor closed unexpectedly while this scene had unsaved changes.");
            ImGui::Text("Scene: %s", m_CurrentScenePath.filename().string().c_str());
            ImGui::TextDisabled("Restore loads the auto-saved copy; save the scene afterwards to keep it.");
            ImGui::Spacing();
            if (ImGui::Button("Restore", ImVec2(140, 0)))
            {
                auto scene = std::make_shared<Scene>();
                SceneSerializer serializer(scene);
                if (m_ViewportPanel)
                    serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
                if (EditorState::Get().IsEditing() && serializer.Deserialize(m_RecoveryCandidate.string()))
                {
                    m_ActiveScene = scene;
                    m_EditorScene = scene;
                    // The restored copy counts as unsaved: the baseline stays that of the scene opened from the
                    // file
                    m_BaselineScene = scene.get();
                    m_SceneBaselineDelay = 0;
                    EditorState::Get().ClearSelection();
                    RefreshAllPanels();
                    SelectEntityEverywhere({});
                    CQ_CORE_INFO("Recovered unsaved changes from {0}", m_RecoveryCandidate.string());
                }
                else
                    CQ_CORE_ERROR("Could not restore {0}", m_RecoveryCandidate.string());
                m_RecoveryCandidate.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Discard", ImVec2(140, 0)))
            {
                std::error_code ec;
                std::filesystem::remove(m_RecoveryCandidate, ec);
                m_RecoveryCandidate.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    bool EditorLayer::WriteThumbnail(bool gameViewOnly)
    {
        // For the Hub project card: the game camera's last frame (otherwise the scene view)
        auto projectDir = Project::GetActiveProjectDirectory();
        if (projectDir.empty())
            return false;
        std::shared_ptr<Framebuffer> fb;
        if (m_GamePanel && m_GamePanel->HasCamera() && m_GamePanel->GetViewportSize().x > 1.0f && m_GamePanel->GetViewportSize().y > 1.0f)
            fb = m_GamePanel->GetFramebuffer();
        else if (!gameViewOnly && m_ViewportPanel && m_ViewportPanel->GetViewportSize().x > 1.0f && m_ViewportPanel->GetViewportSize().y > 1.0f)
            fb = m_ViewportPanel->GetFramebuffer();
        if (!fb)
            return false;
        const auto& spec = fb->GetSpecification();
        return WriteProjectThumbnail(fb->GetColorAttachmentRendererID(0), spec.Width, spec.Height, projectDir / "Library" / "thumbnail.png");
    }

    void EditorLayer::SaveSceneAs()
    {
        if (!EditorState::Get().IsEditing())
        {
            CQ_CORE_WARN("Stop Play mode before saving the scene (changes made while playing are not saved).");
            return;
        }
        struct PreviewGuard
        {
            AnimationWindow* W;
            explicit PreviewGuard(AnimationWindow* w) : W(w) { if (W) W->BeginSceneSave(); }
            ~PreviewGuard() { if (W) W->EndSceneSave(); }
        } previewGuard(m_AnimationWindow.get());
        nfdu8char_t* outPath = nullptr;
        nfdfilteritem_t filters[1] = { { "Scene Files", "cqscene" } };
        nfdresult_t result = NFD_SaveDialogU8(&outPath, filters, 1, nullptr, "Scene.cqscene");
        
        if (result == NFD_OKAY)
        {
            m_CurrentScenePath = outPath;
            
            SceneSerializer serializer(m_EditorScene);
            
            // Give the Viewport camera to the serializer
            if (m_ViewportPanel)
            {
                serializer.SetEditorCamera(&m_ViewportPanel->GetEditorCamera());
            }
            
            serializer.Serialize(m_CurrentScenePath);
            CaptureSceneBaseline();
            WriteThumbnail();
            
            CQ_CORE_INFO("Scene saved as: {0}", outPath);
            NFD_FreePathU8(outPath);
        }
    }

    EditorCamera* EditorLayer::GetEditorCamera()
    {
        if (m_ViewportPanel)
            return &m_ViewportPanel->GetEditorCamera();
        return nullptr;
    }

    void EditorLayer::SelectEntityEverywhere(Entity entity)
    {
        if (entity)
            EditorState::Get().SelectEntity(entity);
        else
            EditorState::Get().ClearSelection();
        if (m_HierarchyPanel) m_HierarchyPanel->SetSelectedEntity(entity);
        if (m_InspectorPanel) m_InspectorPanel->SetSelectedEntity(entity);
        if (m_ViewportPanel) m_ViewportPanel->SetSelectedEntity(entity);
        if (m_AnimatorPanel) m_AnimatorPanel->SetSelectedEntity(entity);
        if (m_ShaderEditorPanel) m_ShaderEditorPanel->SetSelectedEntity(entity);
    }

    // One picture of viewport_dump (RGBA, the bottom row first)
    static void WriteViewportDump(const std::string& folder, int index, uint32_t width, uint32_t height, std::vector<uint8_t>& pixels)
    {
        for (size_t i = 3; i < pixels.size(); i += 4)
            pixels[i] = 255;
        char name[64];
        std::snprintf(name, sizeof(name), "frame_%06d.png", index);
        stbi_flip_vertically_on_write(1);
        stbi_write_png((std::filesystem::path(folder) / name).string().c_str(), (int)width, (int)height, 4, pixels.data(), (int)width * 4);
        stbi_flip_vertically_on_write(0);
    }

    void EditorLayer::FlushViewportDumpSlot(int slot, bool wait)
    {
        ViewportDumpSlot& d = m_ViewportDumpSlots[slot];
        if (d.Index < 0 || !d.Pbo)
            return;
        if (d.Fence)
        {
            glClientWaitSync((GLsync)d.Fence, GL_SYNC_FLUSH_COMMANDS_BIT, wait ? 2000000000ull : 2000000000ull);
            glDeleteSync((GLsync)d.Fence);
            d.Fence = nullptr;
        }
        const size_t bytes = (size_t)d.W * d.H * 4;
        glBindBuffer(GL_PIXEL_PACK_BUFFER, d.Pbo);
        if (const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)bytes, GL_MAP_READ_BIT))
        {
            std::vector<uint8_t> pixels((const uint8_t*)mapped, (const uint8_t*)mapped + bytes);
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            WriteViewportDump(m_ViewportDumpDir, d.Index, d.W, d.H, pixels);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        d.Index = -1;
    }

    void EditorLayer::DumpViewportFrame()
    {
        const int slot = m_ViewportDumpCursor % 4;
        FlushViewportDumpSlot(slot, false);
        auto fb = m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr;
        const glm::vec2 size = m_ViewportPanel ? m_ViewportPanel->GetViewportSize() : glm::vec2(0.0f);
        if (fb && size.x >= 1.0f && size.y >= 1.0f)
        {
            ViewportDumpSlot& d = m_ViewportDumpSlots[slot];
            const auto& spec = fb->GetSpecification();
            d.W = spec.Width;
            d.H = spec.Height;
            const size_t bytes = (size_t)d.W * d.H * 4;
            if (!d.Pbo)
                glCreateBuffers(1, &d.Pbo);
            glNamedBufferData(d.Pbo, (GLsizeiptr)bytes, nullptr, GL_STREAM_READ);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, d.Pbo);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            GLint packBuffer = 0;
            glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packBuffer);
            if (packBuffer)
            {
                glGetTextureImage(fb->GetColorAttachmentRendererID(0), 0, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)bytes, nullptr);
                glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                d.Fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
                d.Index = m_ViewportDumpIndex;
            }
            else
            {
                // Vulkan, Direct3D and Metal have no pixel pack buffers (no picture was written there): read straight into memory
                std::vector<uint8_t> pixels(bytes);
                glGetTextureImage(fb->GetColorAttachmentRendererID(0), 0, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)bytes, pixels.data());
                WriteViewportDump(m_ViewportDumpDir, m_ViewportDumpIndex, d.W, d.H, pixels);
            }
        }
        ++m_ViewportDumpCursor;
        ++m_ViewportDumpIndex;
        if (--m_ViewportDumpLeft <= 0)
            for (int i = 0; i < 4; ++i)
                FlushViewportDumpSlot((m_ViewportDumpCursor + i) % 4, true);
    }

    bool EditorLayer::RecordViewportInFront() const
    {
        const bool viewport = m_ViewportPanel && m_ShowViewport && m_ViewportPanel->IsTabVisible();
        const bool game = m_GamePanel && m_ShowGame && m_GamePanel->IsTabVisible();
        return viewport && !game;
    }

    // 364: the recording takes the shown image of whichever view it started from. Only the Game used to be recorded: with the Viewport in
    // front (while not playing) the Game view was never drawn, so not a single frame went into the recording, the counter stayed at 00:00,
    // and an empty unplayable video (only a header, 261 bytes) was left. A Game recording goes on when the tab goes to the back too (the
    // view is drawn while hidden for the whole recording)
    bool EditorLayer::StartRecording(bool fromViewport, std::string* error)
    {
        glm::vec2 size(0.0f);
        if (fromViewport && m_ViewportPanel)
            size = m_ViewportPanel->GetViewportSize();
        else if (!fromViewport && m_GamePanel)
            size = m_GamePanel->GetViewportSize();
        if (size.x < 2.0f || size.y < 2.0f)
        {
            if (error)
                *error = fromViewport ? "the Viewport is not visible" : "the Game view has no size yet";
            return false;
        }
        if (m_ViewportPanel)
            m_ViewportPanel->SetRecordSource(fromViewport);
        if (m_GamePanel)
            m_GamePanel->SetRecordSource(!fromViewport);
        if (!Recorder::Start((uint32_t)size.x, (uint32_t)size.y))
        {
            if (error)
                *error = Recorder::GetLastError();
            return false;
        }
        if (!fromViewport)
            m_ShowGame = true;
        return true;
    }

    bool* EditorLayer::FindPanelVisibilityFlag(const std::string& name)
    {
        std::string n = name;
        std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (n == "hierarchy") return &m_ShowHierarchy;
        if (n == "inspector") return &m_ShowInspector;
        if (n == "log") return &m_ShowLog;
        if (n == "console" || n == "terminal") return &m_ShowConsole;
        if (n == "contentbrowser" || n == "content browser" || n == "assets") return &m_ShowContentBrowser;
        if (n == "viewport" || n == "scene") return &m_ShowViewport;
        if (n == "game") return &m_ShowGame;
        if (n == "lighting") return &m_ShowLighting;
        if (n == "occlusion" || n == "occlusionculling" || n == "occlusion culling") return &m_ShowOcclusion;
        if (n == "audiomixer" || n == "audio mixer" || n == "mixer") return &m_ShowAudioMixer;
        if (n == "profiler") return &m_ShowProfiler;
        if (n == "build" || n == "buildsettings" || n == "build settings") return &m_ShowBuildSettings;
        if (n == "multiplayer" || n == "network") return &m_ShowMultiplayer;
        if (n == "timeline") return &m_ShowTimeline;
        if (n == "animation") return &m_ShowAnimation;
        if (n == "spriteeditor" || n == "sprite editor") return &m_ShowSpriteEditor;
        if (n == "terrain") return &m_ShowTerrain;
        if (n == "tilepalette" || n == "tile palette" || n == "tiles") return &m_ShowTilePalette;
        if (n == "addons" || n == "addonmanager" || n == "addon manager") return &m_ShowAddonManager;
        if (n == "projectsettings" || n == "project settings") return &m_ShowProjectSettings;
        if (n == "stats") return &m_ShowStats;
        if (n == "shader" || n == "shadergraph") return &m_ShowShaderGraph;
        if (n == "navigation") return &m_ShowNavigation;
        if (n == "ai") return &m_ShowAIPanel;
        return nullptr;
    }

    void EditorLayer::RegisterAutomationCommands()
    {
        using Args = Automation::CommandArgs;

        auto EditorEntityName = [](Entity e) { return e.GetComponent<TagComponent>().Tag; };
        Automation::RegisterCommand("select", [this, EditorEntityName](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ActiveScene) { err = "select <entity name> [more names...] | select --all <name> | select --none"; return false; }
            if (a[1] == "--none") { SelectEntityEverywhere({}); return true; }
            // Multiple selection: "select A B C" or all objects with the same name "select --all
            // Box"
            if (a.size() > 2)
            {
                std::vector<Entity> list;
                const bool all = a[1] == "--all";
                for (size_t i = all ? 2 : 1; i < a.size(); ++i)
                    m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) {
                        if (tag.Tag == a[i] && (all || std::none_of(list.begin(), list.end(), [&](Entity e) { return EditorEntityName(e) == a[i]; })))
                            list.push_back(Entity{ id, m_ActiveScene.get() });
                    });
                if (list.empty()) { err = "no entities matched"; return false; }
                SelectEntityEverywhere(list.front());
                if (list.size() > 1)
                {
                    EditorState::Get().SelectMultipleEntities(list);
                    UpdateHierarchySelection();
                }
                return true;
            }
            Entity found{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) {
                if (!found && tag.Tag == a[1])
                    found = Entity{ id, m_ActiveScene.get() };
            });
            if (!found) { err = "entity '" + a[1] + "' not found"; return false; }
            SelectEntityEverywhere(found);
            return true;
        });
        Automation::RegisterCommand("play", [this](const Args&, std::string&) { OnPlayButtonPressed(); return true; });
        Automation::RegisterCommand("shading", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ViewportPanel) { err = "shading <shaded|wireframe|unlit|normals|lighting|metalrough|ao|pathtracing|metallic|roughness>"; return false; }
            static const char* names[] = { "shaded", "wireframe", "unlit", "normals", "lighting", "metalrough", "ao", "pathtracing", "metallic", "roughness" };
            static_assert(sizeof(names) / sizeof(names[0]) == (size_t)ViewportShading::Count, "shading names");
            for (int i = 0; i < (int)ViewportShading::Count; ++i)
                if (a[1] == names[i]) { m_ViewportPanel->SetShading((ViewportShading)i); return true; }
            err = "unknown shading mode " + a[1];
            return false;
        });
        // pathtracer expect_samples <n|>n|<n> | reset | bounces <n> | max <n> | spp <n>
        Automation::RegisterCommand("pathtracer", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "pathtracer expect_samples|reset|bounces|max|spp"; return false; }
            auto& st = PathTracer::GetSettings();
            if (a[1] == "reset") { PathTracer::Reset(); return true; }
            if (a[1] == "expect_texture_layers" && a.size() > 2)
            {
                // 315: the number of colour textures sampled at the primary hit (">N" / "<N" / "N")
                const int n = RayTracingScene::GetTextureLayerCount();
                Automation::Report("PATHTRACER texture layers = " + std::to_string(n));
                const std::string& c = a[2];
                const int v = std::atoi(c.c_str() + ((c[0] == '>' || c[0] == '<') ? 1 : 0));
                const bool ok = c[0] == '>' ? n > v : c[0] == '<' ? n < v : n == v;
                if (!ok) { err = "texture layers " + std::to_string(n); return false; }
                return true;
            }
            if (a.size() < 3) { err = "missing value"; return false; }
            if (a[1] == "bounces") { st.MaxBounces = std::stoi(a[2]); return true; }
            if (a[1] == "max") { st.MaxSamples = std::stoi(a[2]); return true; }
            if (a[1] == "spp") { st.SamplesPerFrame = std::stoi(a[2]); return true; }
            if (a[1] == "temporal") { st.TemporalAccumulation = std::stoi(a[2]) != 0; return true; }
            if (a[1] == "expect_samples")
            {
                const int n = PathTracer::GetSampleCount();
                Automation::Report("PATHTRACER samples = " + std::to_string(n) + ", triangles = " + std::to_string(PathTracer::GetTriangleCount()));
                const bool ok = a[2][0] == '>' ? n > std::stoi(a[2].substr(1)) : a[2][0] == '<' ? n < std::stoi(a[2].substr(1)) : n == std::stoi(a[2]);
                if (!ok) { err = "samples " + std::to_string(n); return false; }
                return true;
            }
            err = "unknown pathtracer command " + a[1];
            return false;
        });
        Automation::RegisterCommand("thumbnail_test", [this](const Args& a, std::string& err) {
            // thumbnail_test prepare: removes the project's picture and marks it small (as a template project's); thumbnail_test expect <width>: its width now
            const auto dir = Project::GetActiveProjectDirectory();
            if (a.size() < 2 || dir.empty()) { err = "thumbnail_test prepare | expect <width>"; return false; }
            const auto file = dir / "Library" / "thumbnail.png";
            if (a[1] == "prepare")
            {
                std::error_code ec;
                std::filesystem::remove(file, ec);
                m_ThumbnailSmall = true;
                return true;
            }
            uint32_t width = 0;
            std::ifstream png(file, std::ios::binary);
            unsigned char head[24] = {};
            if (png.read(reinterpret_cast<char*>(head), 24))
                width = ((uint32_t)head[16] << 24) | ((uint32_t)head[17] << 16) | ((uint32_t)head[18] << 8) | head[19];
            Automation::Report("THUMBNAIL width = " + std::to_string(width));
            if (a.size() < 3 || width != (uint32_t)std::atoi(a[2].c_str())) { err = "thumbnail width " + std::to_string(width); return false; }
            return true;
        });
        Automation::RegisterCommand("viewport_drag2d", [this](const Args& a, std::string& err) {
            // viewport_drag2d <wx0> <wy0> <wx1> <wy1>: a drag in world coordinates in the 2D view
            if (a.size() < 5 || !m_ViewportPanel) { err = "viewport_drag2d x0 y0 x1 y1"; return false; }
            const glm::vec2 p0 = m_ViewportPanel->WorldToScreen2D({ (float)std::atof(a[1].c_str()), (float)std::atof(a[2].c_str()) });
            const glm::vec2 p1 = m_ViewportPanel->WorldToScreen2D({ (float)std::atof(a[3].c_str()), (float)std::atof(a[4].c_str()) });
            Automation::QueueMouseDrag(p0.x, p0.y, p1.x, p1.y, 16);
            return true;
        });
        Automation::RegisterCommand("viewport_click", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ViewportPanel) { err = "viewport_click <nx 0..1> <ny 0..1>"; return false; }
            const glm::vec2* b = m_ViewportPanel->GetViewportBounds();
            ImVec2 origin = ImGui::GetMainViewport()->Pos;
            float x = b[0].x - origin.x + (b[1].x - b[0].x) * (float)std::atof(a[1].c_str());
            float y = b[0].y - origin.y + (b[1].y - b[0].y) * (float)std::atof(a[2].c_str());
            return Automation::ExecuteCommandLine("click " + std::to_string((int)x) + " " + std::to_string((int)y), err);
        });
        Automation::RegisterCommand("mixer_tone", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "mixer_tone <group> [freq] [seconds]"; return false; }
            auto& mixer = AudioMixer::Get();
            if (!mixer.FindGroup(a[1])) { err = "no mixer group " + a[1]; return false; }
            mixer.PlayTestTone(a[1], a.size() > 2 ? (float)std::atof(a[2].c_str()) : 440.0f, a.size() > 3 ? (float)std::atof(a[3].c_str()) : 1.0f);
            return true;
        });
        Automation::RegisterCommand("mixer_set", [](const Args& a, std::string& err) {
            // mixer_set <group> volume|mute|solo|effect <value>
            if (a.size() < 4) { err = "mixer_set <group> <volume|mute|solo|effect> <value>"; return false; }
            auto& mixer = AudioMixer::Get();
            MixerGroup* g = mixer.FindGroup(a[1]);
            if (!g) { err = "no mixer group " + a[1]; return false; }
            if (a[2] == "volume") g->VolumeDb = (float)std::atof(a[3].c_str());
            else if (a[2] == "mute") g->Mute = a[3] == "on" || a[3] == "1";
            else if (a[2] == "solo") g->Solo = a[3] == "on" || a[3] == "1";
            else if (a[2] == "effect")
            {
                for (int t = 0; t < (int)MixerEffectType::Count; ++t)
                    if (a[3] == MixerEffect::GetTypeName((MixerEffectType)t))
                    {
                        g->Effects.push_back(MixerEffect::CreateDefault((MixerEffectType)t));
                        mixer.RebuildChain(a[1]);
                        return true;
                    }
                err = "unknown effect " + a[3];
                return false;
            }
            else { err = "unknown property " + a[2]; return false; }
            return true;
        });
        // audio expect_clip <entity> <file suffix> | expect_plays <entity> <at least n>  (Audio Random
        // Container)
        Automation::RegisterCommand("audio", [this](const Args& a, std::string& err) {
            if (a.size() < 4 || !m_ActiveScene) { err = "audio expect_clip|expect_plays <entity> <value>"; return false; }
            Entity e{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) {
                if (!e && tag.Tag == a[2]) e = Entity{ id, m_ActiveScene.get() };
            });
            if (!e || !e.HasComponent<AudioSourceComponent>()) { err = "no audio source on " + a[2]; return false; }
            const auto& s = e.GetComponent<AudioSourceComponent>();
            Automation::Report("AUDIO " + a[2] + " clip=" + s.ContainerClip + " plays=" + std::to_string(s.ContainerPlays));
            if (a[1] == "expect_clip")
            {
                const bool ok = s.ContainerClip.size() >= a[3].size() && s.ContainerClip.compare(s.ContainerClip.size() - a[3].size(), a[3].size(), a[3]) == 0;
                if (!ok) { err = "clip is " + s.ContainerClip; return false; }
                return true;
            }
            if (a[1] == "expect_plays")
            {
                if (s.ContainerPlays < std::atoi(a[3].c_str())) { err = "plays " + std::to_string(s.ContainerPlays); return false; }
                return true;
            }
            err = "unknown audio command";
            return false;
        });
        Automation::RegisterCommand("expect_meter", [](const Args& a, std::string& err) {
            // expect_meter <group> <above|below> <dB>
            if (a.size() < 4) { err = "expect_meter <group> <above|below> <dB>"; return false; }
            MixerGroup* g = AudioMixer::Get().FindGroup(a[1]);
            if (!g) { err = "no mixer group " + a[1]; return false; }
            float db = AudioMixer::LinearToDb(std::max(g->RT->DisplayPeakL, g->RT->DisplayPeakR));
            float want = (float)std::atof(a[3].c_str());
            bool ok = a[2] == "above" ? db > want : db < want;
            Automation::Report("METER " + a[1] + " " + std::to_string(db) + " dB");
            if (!ok) { err = "meter " + a[1] + " = " + std::to_string(db) + " dB, expected " + a[2] + " " + a[3]; return false; }
            return true;
        });
        Automation::RegisterCommand("sprite_editor", [this](const Args& a, std::string& err) {
            // sprite_editor open <path> | slice grid <w> <h> | slice count <c> <r> | slice auto | apply
            if (a.size() < 2 || !m_SpriteEditorPanel) { err = "sprite_editor open <path> | slice ... | apply"; return false; }
            auto& se = *m_SpriteEditorPanel;
            if (a[1] == "open" && a.size() > 2)
            {
                std::filesystem::path path = a[2];
                if (path.is_relative() && Project::GetActive())
                    path = Project::GetActiveProjectDirectory() / path;   // a project-relative path (Assets/...)
                m_ShowSpriteEditor = true;
                if (!se.Open(path)) { err = "cannot open " + a[2]; return false; }
                return true;
            }
            if (a[1] == "slice" && a.size() > 2)
            {
                if (a[2] == "auto") se.SliceAutomatic();
                else if (a[2] == "grid" && a.size() > 4) se.SliceGridBySize({ std::atoi(a[3].c_str()), std::atoi(a[4].c_str()) });
                else if (a[2] == "count" && a.size() > 4) se.SliceGridByCount({ std::atoi(a[3].c_str()), std::atoi(a[4].c_str()) });
                else { err = "slice auto | grid <w> <h> | count <cols> <rows>"; return false; }
                Automation::Report("SPRITES " + std::to_string(se.GetSheet().Sprites.size()));
                return true;
            }
            if (a[1] == "apply") return se.Apply();
            if (a[1] == "expect_count" && a.size() > 2)
            {
                int want = std::atoi(a[2].c_str());
                if ((int)se.GetSheet().Sprites.size() != want) { err = "sprite count " + std::to_string(se.GetSheet().Sprites.size()) + " != " + a[2]; return false; }
                return true;
            }
            auto F = [&](size_t i) { return (float)std::atof(a[i].c_str()); };
            using EM = SpriteEditorPanel::EditorMode;
            using ST = SpriteEditorPanel::SkinTool;
            if (a[1] == "mode" && a.size() > 2)
            {
                static const std::map<std::string, EM> modes = { { "sprite", EM::Sprite }, { "outline", EM::Outline }, { "physics", EM::Physics }, { "secondary", EM::Secondary }, { "skin", EM::Skin } };
                auto it = modes.find(a[2]);
                if (it == modes.end()) { err = "mode sprite|outline|physics|secondary|skin"; return false; }
                se.SetMode(it->second);
                return true;
            }
            if (a[1] == "select" && a.size() > 2) { se.SelectSprite(std::atoi(a[2].c_str())); return true; }
            if (a[1] == "generate") { se.GenerateShapes(a.size() > 2 ? F(2) : 0.5f); return true; }
            if ((a[1] == "click" && a.size() > 3) || (a[1] == "drag" && a.size() > 5))
            {
                const glm::vec2 p0 = se.CanvasPoint({ F(2), F(3) });
                if (a[1] == "click") { Automation::QueueMouseClick(p0.x, p0.y); return true; }
                const glm::vec2 p1 = se.CanvasPoint({ F(4), F(5) });
                Automation::QueueMouseDrag(p0.x, p0.y, p1.x, p1.y, 16);
                return true;
            }
            if (a[1] == "expect_shapes" && a.size() > 2)
            {
                const int selected = se.GetSelectedSprite();
                if (selected < 0 || selected >= (int)se.GetSheet().Sprites.size()) { err = "no selected sprite"; return false; }
                const auto& def = se.GetSheet().Sprites[(size_t)selected];
                const auto& shapes = se.GetMode() == EM::Physics ? def.PhysicsShapes : def.Outlines;
                size_t points = 0;
                for (const auto& shape : shapes) points += shape.size();
                Automation::Report("SHAPES " + std::to_string(shapes.size()) + " POINTS " + std::to_string(points));
                if ((int)shapes.size() < std::atoi(a[2].c_str())) { err = "shapes " + std::to_string(shapes.size()) + " < " + a[2]; return false; }
                if (a.size() > 3 && (int)points != std::atoi(a[3].c_str())) { err = "points " + std::to_string(points) + " != " + a[3]; return false; }
                return true;
            }
            if (a[1] == "secondary" && a.size() > 3) { se.AddSecondaryTexture(a[2], a[3]); return true; }
            if (a[1] == "tool" && a.size() > 2)
            {
                static const std::map<std::string, ST> tools = { { "pose", ST::PreviewPose }, { "edit_bone", ST::EditBone }, { "create_bone", ST::CreateBone }, { "split_bone", ST::SplitBone },
                    { "auto_geometry", ST::AutoGeometry }, { "edit_geometry", ST::EditGeometry }, { "create_vertex", ST::CreateVertex },
                    { "auto_weights", ST::AutoWeights }, { "weight_slider", ST::WeightSlider }, { "weight_brush", ST::WeightBrush },
                    { "create_edge", ST::CreateEdge }, { "split_edge", ST::SplitEdge } };
                auto it = tools.find(a[2]);
                if (it == tools.end()) { err = "unknown skin tool"; return false; }
                se.SetSkinTool(it->second);
                return true;
            }
            if (a[1] == "bone" && a.size() > 5) { se.SkinAddBone({ F(2), F(3) }, { F(4), F(5) }, a.size() > 6 ? std::atoi(a[6].c_str()) : -1); return true; }
            if (a[1] == "auto_geometry") { se.SkinAutoGeometry(a.size() > 2 ? std::atoi(a[2].c_str()) : 12, 1); return true; }
            if (a[1] == "auto_weights") { se.SkinAutoWeights(); return true; }
            if (a[1] == "pose" && a.size() > 3) { se.SkinSetPose(std::atoi(a[2].c_str()), F(3)); return true; }
            // skin edge <a> <b> | expect_edge <a> <b> <0|1> | split_edge <a> <b> <t> | influence <bone> <0|1> | copy_rig | paste_rig [bones|mesh]
            //      | expect_weight <vertex> <bone> <min> <max>
            // edge_xy / expect_edge_xy / split_edge_xy: vertices by their pixel position inside the slice (the nearest vertex); edge_xy ... fail = must not be added
            //      | expect_area <area>: the total area of the triangles (the mesh without gaps and overlaps)
            auto nearestVertex = [&](float x, float y) {
                const int selected = se.GetSelectedSprite();
                if (selected < 0 || selected >= (int)se.GetSheet().Sprites.size()) return -1;
                const auto& verts = se.GetSheet().Sprites[(size_t)selected].Skin.Vertices;
                int best = -1;
                float bestD = 1e30f;
                for (int i = 0; i < (int)verts.size(); ++i)
                    if (float d = glm::length(verts[(size_t)i] - glm::vec2(x, y)); d < bestD) { bestD = d; best = i; }
                return best;
            };
            if (a[1] == "edge_xy" && a.size() > 5)
            {
                std::string message;
                const bool ok = se.SkinCreateEdge(nearestVertex(F(2), F(3)), nearestVertex(F(4), F(5)), &message);
                const bool wantFail = a.size() > 6 && a[6] == "fail";
                Automation::Report("SKIN edge " + std::string(ok ? "added" : "refused: " + message));
                if (ok == wantFail) { err = ok ? "edge was added" : "edge failed: " + message; return false; }
                return true;
            }
            if (a[1] == "expect_edge_xy" && a.size() > 6)
            {
                const bool has = se.SkinHasEdge(nearestVertex(F(2), F(3)), nearestVertex(F(4), F(5)));
                if (has != (a[6] == "1")) { err = std::string("edge ") + (has ? "exists" : "missing"); return false; }
                return true;
            }
            if (a[1] == "split_edge_xy" && a.size() > 6)
            {
                if (se.SkinSplitEdge(nearestVertex(F(2), F(3)), nearestVertex(F(4), F(5)), F(6)) < 0) { err = "no such edge"; return false; }
                return true;
            }
            if (a[1] == "expect_area" && a.size() > 2)
            {
                const int selected = se.GetSelectedSprite();
                if (selected < 0 || selected >= (int)se.GetSheet().Sprites.size()) { err = "no selected sprite"; return false; }
                const auto& skin = se.GetSheet().Sprites[(size_t)selected].Skin;
                float area = 0.0f;
                for (size_t t = 0; t + 2 < skin.Indices.size(); t += 3)
                {
                    const glm::vec2 p0 = skin.Vertices[skin.Indices[t]], p1 = skin.Vertices[skin.Indices[t + 1]], p2 = skin.Vertices[skin.Indices[t + 2]];
                    area += 0.5f * std::abs((p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x));
                }
                Automation::Report("SKIN area " + std::to_string(area) + " triangles " + std::to_string(skin.Indices.size() / 3));
                if (std::abs(area - F(2)) > 0.5f) { err = "mesh area " + std::to_string(area); return false; }
                return true;
            }
            if (a[1] == "expect_weight_xy" && a.size() > 6)
            {
                const int v = nearestVertex(F(2), F(3));
                const int selected = se.GetSelectedSprite();
                if (v < 0) { err = "no vertex"; return false; }
                const auto& skin = se.GetSheet().Sprites[(size_t)selected].Skin;
                const int bone = std::atoi(a[4].c_str());
                float w = 0.0f;
                for (int k = 0; k < 4; ++k)
                    if (skin.BoneIndex[(size_t)v][k] == bone) w = skin.BoneWeight[(size_t)v][k];
                Automation::Report("SKIN weight at " + a[2] + "," + a[3] + " bone" + a[4] + " = " + std::to_string(w));
                if (w < F(5) - 1e-4f || w > F(6) + 1e-4f) { err = "weight " + std::to_string(w); return false; }
                return true;
            }
            if (a[1] == "edge" && a.size() > 3)
            {
                std::string message;
                if (!se.SkinCreateEdge(std::atoi(a[2].c_str()), std::atoi(a[3].c_str()), &message)) { err = "edge failed: " + message; return false; }
                return true;
            }
            if (a[1] == "expect_edge" && a.size() > 4)
            {
                const bool has = se.SkinHasEdge(std::atoi(a[2].c_str()), std::atoi(a[3].c_str()));
                if (has != (a[4] == "1")) { err = std::string("edge ") + a[2] + "-" + a[3] + (has ? " exists" : " missing"); return false; }
                return true;
            }
            if (a[1] == "split_edge" && a.size() > 4)
            {
                const int p = se.SkinSplitEdge(std::atoi(a[2].c_str()), std::atoi(a[3].c_str()), F(4));
                Automation::Report("SKIN split vertex " + std::to_string(p));
                if (p < 0) { err = "no such edge"; return false; }
                return true;
            }
            if (a[1] == "influence" && a.size() > 3) { se.SkinSetBoneInfluence(std::atoi(a[2].c_str()), a[3] == "1"); return true; }
            if (a[1] == "copy_rig") { se.SkinCopyRig(); return true; }
            if (a[1] == "paste_rig")
            {
                const bool bones = a.size() < 3 || a[2] == "bones", mesh = a.size() < 3 || a[2] == "mesh";
                if (!se.SkinPasteRig(bones, mesh)) { err = "paste rig failed"; return false; }
                return true;
            }
            if (a[1] == "expect_weight" && a.size() > 5)
            {
                const int selected = se.GetSelectedSprite();
                if (selected < 0 || selected >= (int)se.GetSheet().Sprites.size()) { err = "no selected sprite"; return false; }
                const auto& skin = se.GetSheet().Sprites[(size_t)selected].Skin;
                const int v = std::atoi(a[2].c_str()), bone = std::atoi(a[3].c_str());
                if (v < 0 || v >= (int)skin.Vertices.size()) { err = "no vertex " + a[2]; return false; }
                float w = 0.0f;
                for (int k = 0; k < 4; ++k)
                    if (skin.BoneIndex[(size_t)v][k] == bone) w = skin.BoneWeight[(size_t)v][k];
                Automation::Report("SKIN weight v" + a[2] + " bone" + a[3] + " = " + std::to_string(w));
                if (w < F(4) - 1e-4f || w > F(5) + 1e-4f) { err = "weight " + std::to_string(w); return false; }
                return true;
            }
            if (a[1] == "expect_skin" && a.size() > 3)
            {
                const int selected = se.GetSelectedSprite();
                if (selected < 0 || selected >= (int)se.GetSheet().Sprites.size()) { err = "no selected sprite"; return false; }
                const auto& skin = se.GetSheet().Sprites[(size_t)selected].Skin;
                Automation::Report("SKIN bones " + std::to_string(skin.Bones.size()) + " vertices " + std::to_string(skin.Vertices.size()) + " triangles " + std::to_string(skin.Indices.size() / 3));
                if ((int)skin.Bones.size() != std::atoi(a[2].c_str())) { err = "bones " + std::to_string(skin.Bones.size()) + " != " + a[2]; return false; }
                if ((int)skin.Vertices.size() < std::atoi(a[3].c_str())) { err = "vertices " + std::to_string(skin.Vertices.size()) + " < " + a[3]; return false; }
                return true;
            }
            err = "unknown sprite_editor command";
            return false;
        });
        Automation::RegisterCommand("terrain", [this](const Args& a, std::string& err) {
            // terrain create [res] | generate [seed] | tool <raise|smooth|flatten|noise|paint|none> | stroke <x> <z> <seconds> [invert] | autopaint
            if (a.size() < 2 || !m_TerrainPanel) { err = "terrain create|generate|tool|stroke|autopaint|expect_height"; return false; }
            SyncPanelContexts();
            auto& tp = *m_TerrainPanel;
            if (a[1] == "create")
            {
                Entity e = TerrainPanel::CreateTerrain(m_ActiveScene.get(), a.size() > 2 ? std::atoi(a[2].c_str()) : 129);
                SelectEntityEverywhere(e);
                return (bool)e;
            }
            Entity e = tp.GetTarget();
            if (!e) { err = "no terrain"; return false; }
            auto& t = e.GetComponent<TerrainComponent>();
            if (a[1] == "generate")
            {
                if (a.size() > 2) tp.GetNoise().Seed = std::atoi(a[2].c_str());
                TerrainSystem::GenerateNoise(t, tp.GetNoise());
                TerrainSystem::AutoPaint(t);
                return true;
            }
            if (a[1] == "autopaint") { TerrainSystem::AutoPaint(t); return true; }
            if (a[1] == "tool" && a.size() > 2)
            {
                static const char* names[] = { "raise", "smooth", "flatten", "noise", "paint" };
                tp.SetTool(TerrainPanel::Tool::None);
                for (int i = 0; i < 5; ++i)
                    if (a[2] == names[i]) tp.SetTool((TerrainPanel::Tool)i);
                return true;
            }
            if (a[1] == "brush" && a.size() > 3)
            {
                tp.GetBrush().Radius = (float)std::atof(a[2].c_str());
                tp.GetBrush().Strength = (float)std::atof(a[3].c_str());
                if (a.size() > 4) tp.GetBrush().Layer = std::atoi(a[4].c_str());
                return true;
            }
            if (a[1] == "stroke" && a.size() > 4)
            {
                float secs = (float)std::atof(a[4].c_str());
                bool invert = a.size() > 5 && a[5] == "invert";
                for (float tt = 0.0f; tt < secs; tt += 1.0f / 60.0f)
                    tp.ApplyStroke(e, { (float)std::atof(a[2].c_str()), (float)std::atof(a[3].c_str()) }, 1.0f / 60.0f, invert);
                return true;
            }
            // terrain brush_asset <path.cqbrush|none> | layer_asset <i> <path.cqterrainlayer|none> |
            // expect_layer <i> <tint r g b | tiling v | texture <suffix>> (the value synced from the
            // asset)
            if (a[1] == "brush_asset" && a.size() > 2)
            {
                tp.GetBrush().Brush = a[2] == "none" ? std::string() : SceneSerializer::ResolveAssetPath(a[2]);
                return true;
            }
            if (a[1] == "layer_asset" && a.size() > 3)
            {
                const int i = std::atoi(a[2].c_str());
                if (i < 0 || i >= t.LayerCount) { err = "no layer " + a[2]; return false; }
                t.Layers[(size_t)i].Asset = a[3] == "none" ? std::string() : SceneSerializer::ResolveAssetPath(a[3]);
                return true;
            }
            if (a[1] == "expect_layer" && a.size() > 4)
            {
                const int i = std::atoi(a[2].c_str());
                if (i < 0 || i >= t.LayerCount) { err = "no layer " + a[2]; return false; }
                TerrainSystem::UpdateGPU(t);   // sync from the asset
                const auto& l = t.Layers[(size_t)i];
                if (a[3] == "tint" && a.size() > 6)
                {
                    const glm::vec3 want((float)std::atof(a[4].c_str()), (float)std::atof(a[5].c_str()), (float)std::atof(a[6].c_str()));
                    Automation::Report("TERRAIN layer " + a[2] + " tint=" + std::to_string(l.Tint.r) + "," + std::to_string(l.Tint.g) + "," + std::to_string(l.Tint.b));
                    if (glm::length(l.Tint - want) > 0.01f) { err = "tint differs"; return false; }
                    return true;
                }
                if (a[3] == "tiling")
                {
                    Automation::Report("TERRAIN layer " + a[2] + " tiling=" + std::to_string(l.Tiling));
                    if (std::fabs(l.Tiling - (float)std::atof(a[4].c_str())) > 0.01f) { err = "tiling differs"; return false; }
                    return true;
                }
                if (a[3] == "texture")
                {
                    Automation::Report("TERRAIN layer " + a[2] + " texture=" + l.TexturePath);
                    if (l.TexturePath.size() < a[4].size() || l.TexturePath.compare(l.TexturePath.size() - a[4].size(), a[4].size(), a[4]) != 0)
                    { err = "texture " + l.TexturePath; return false; }
                    return true;
                }
            }
            if (a[1] == "expect_height" && a.size() > 5)
            {
                float h = TerrainSystem::GetHeightLocal(t, (float)std::atof(a[2].c_str()), (float)std::atof(a[3].c_str()));
                float want = (float)std::atof(a[5].c_str());
                Automation::Report("TERRAIN height=" + std::to_string(h));
                bool ok = a[4] == "above" ? h > want : h < want;
                if (!ok) { err = "height " + std::to_string(h) + " not " + a[4] + " " + a[5]; return false; }
                return true;
            }
            err = "unknown terrain command";
            return false;
        });
        Automation::RegisterCommand("tile", [this](const Args& a, std::string& err) {
            // tile create <rect|hex|hexflat|iso> [xy|xz] [3d] | tool <paint|box|fill|erase|picker|none> | brush <size> [tile]
            //      | apply <x> <y> [<x2> <y2>] [invert] | set <x> <y> <tile> | expect <x> <y> <tile|-1> | expect_count <n>
            //      | expect_selected <tile> | expect_hover <x> <y> | expect_path <x0> <y0> <x1> <y1> <cells|none>
            //      | expect_distance <x0> <y0> <x1> <y1> <d> | drag <x0> <y0> <x1> <y1> [steps] | click <x> <y> | hover <x> <y>
            //      | undo | redo
            if (a.size() < 2 || !m_TilePalettePanel) { err = "tile create|tool|brush|apply|set|expect|expect_count|expect_path|drag|click|undo|redo"; return false; }
            SyncPanelContexts();
            auto& tp = *m_TilePalettePanel;
            auto I = [&](size_t i) { return i < a.size() ? std::atoi(a[i].c_str()) : 0; };
            if (a[1] == "create")
            {
                const std::string kind = a.size() > 2 ? a[2] : "rect";
                GridLayout layout = kind == "hex" ? GridLayout::HexagonPointyTop : kind == "hexflat" ? GridLayout::HexagonFlatTop
                                  : kind == "iso" ? GridLayout::Isometric : GridLayout::Rectangle;
                GridPlane plane = a.size() > 3 && a[3] == "xz" ? GridPlane::XZ : GridPlane::XY;
                Entity e = TilePalettePanel::CreateTilemap(m_ActiveScene.get(), layout, plane, a.size() > 4 && a[4] == "3d");
                m_ShowTilePalette = true;
                SelectEntityEverywhere(e);
                return (bool)e;
            }
            // tile palette <path.cqpalette> | pick_asset <i> (pick the i-th tile of the palette asset; adds it
            // to the map)
            if (a[1] == "palette" && a.size() > 2)
            {
                std::string p = a[2];
                for (size_t i = 3; i < a.size(); ++i) p += " " + a[i];
                tp.SetPaletteAsset(p);
                m_ShowTilePalette = true;
                return true;
            }
            if (a[1] == "pick_asset")
            {
                if (!tp.SelectPaletteAssetTile(I(2))) { err = "cannot pick palette tile " + a[2]; return false; }
                return true;
            }
            if (a[1] == "active" && a.size() > 2)
            {
                if (a[2] == "none") { tp.SetActiveTilemap({}); return true; }
                Entity found;
                m_ActiveScene->m_Registry.view<TilemapComponent, TagComponent>().each([&](auto h, auto&, auto& tag) {
                    if (tag.Tag == a[2]) found = Entity{ h, m_ActiveScene.get() };
                });
                if (!found) { err = "no tilemap named " + a[2]; return false; }
                tp.SetActiveTilemap(found);
                return true;
            }
            Entity e = tp.GetTarget();
            if (!e) { err = "no tilemap"; return false; }
            auto& map = e.GetComponent<TilemapComponent>();
            const GridComponent& g = GridSystem::GridOf(e);
            if (a[1] == "select" && a.size() > 5) { tp.SetSelection({ I(2), I(3) }, { I(4), I(5) }); return true; }
            if (a[1] == "move_selection" && a.size() > 3) { tp.MoveSelection(e, { I(2), I(3) }); return true; }
            if (a[1] == "delete_selection") { tp.DeleteSelection(e); return true; }
            if (a[1] == "copy_selection") { tp.CopySelectionToBrush(e); return true; }
            if (a[1] == "expect_transform" && a.size() > 4)
            {
                auto it = map.Cells.find(GridKey(I(2), I(3)));
                const int have = it == map.Cells.end() ? -1 : (int)it->second.Transform;
                if (have != I(4)) { err = "transform (" + a[2] + "," + a[3] + ") = " + std::to_string(have) + ", expected " + a[4]; return false; }
                return true;
            }
            if (a[1] == "expect_color" && a.size() > 4)
            {
                auto it = map.Cells.find(GridKey(I(2), I(3)));
                const float have = it == map.Cells.end() ? -1.0f : it->second.Color.r;
                if (std::abs(have - std::stof(a[4])) > 0.01f) { err = "color.r (" + a[2] + "," + a[3] + ") = " + std::to_string(have); return false; }
                return true;
            }
            if (a[1] == "expect_stamp" && a.size() > 2)
            {
                if ((int)tp.GetStamp().size() != I(2)) { err = "stamp has " + std::to_string(tp.GetStamp().size()) + " cells"; return false; }
                return true;
            }
            if (a[1] == "expect_objects" && a.size() > 2)
            {
                int n = 0;
                for (Entity c : e.GetChildren()) n += c.HasComponent<TransformComponent>() ? 1 : 0;
                if (n != I(2)) { err = "tilemap has " + std::to_string(n) + " child objects"; return false; }
                return true;
            }
            if (a[1] == "tile_flag" && a.size() > 4)
            {
                const int i = I(2);
                if (i < 0 || i >= (int)map.Palette.size()) { err = "no palette entry " + a[2]; return false; }
                auto& def = map.Palette[(size_t)i];
                const bool on = a[4] == "1" || a[4] == "true";
                if (a[3] == "lock_color") def.LockColor = on;
                else if (a[3] == "lock_transform") def.LockTransform = on;
                else if (a[3] == "sprite_collider") { def.Solid = true; def.SpriteCollider = on; }
                else if (a[3] == "gameobject") { def.GameObject = a[4]; def.GameObjectRuntimeOnly = a.size() < 6 || a[5] != "editor"; }
                else { err = "tile_flag <i> lock_color|lock_transform|sprite_collider|gameobject"; return false; }
                map.Version++;
                return true;
            }
            // tile expect_texture <x> <y> <file-name-suffix> [rotation]: Rule / Animated Tile resolution
            if (a[1] == "expect_texture" && a.size() > 4)
            {
                GridSystem::SyncTileAssets(map);
                int rot = 0;
                const std::string tex = GridSystem::ResolveTileTexture(map, { I(2), I(3) }, rot, ImGui::GetTime());
                Automation::Report("TILE " + a[2] + "," + a[3] + " texture=" + tex + " rot=" + std::to_string(rot));
                const bool texOk = tex.size() >= a[4].size() && tex.compare(tex.size() - a[4].size(), a[4].size(), a[4]) == 0;
                const bool rotOk = a.size() < 6 || std::atoi(a[5].c_str()) == rot;
                if (!texOk || !rotOk) { err = "texture " + tex + " rot " + std::to_string(rot); return false; }
                return true;
            }
            // The viewport screen position of the cell centre
            auto cellScreen = [&](int x, int y, ImVec2& out) {
                if (!m_ViewportPanel) return false;
                const glm::vec2* b = m_ViewportPanel->GetViewportBounds();
                glm::vec2 size = b[1] - b[0];
                if (size.x <= 0.0f || size.y <= 0.0f) return false;
                glm::vec4 c = m_ViewportPanel->GetEditorCamera().GetViewProjection() * glm::vec4(GridSystem::CellToWorld(e, { x, y }), 1.0f);
                if (c.w <= 1e-4f) return false;
                glm::vec3 ndc = glm::vec3(c) / c.w;
                out = ImVec2(b[0].x + (ndc.x * 0.5f + 0.5f) * size.x, b[0].y + (1.0f - (ndc.y * 0.5f + 0.5f)) * size.y);
                return true;
            };
            if (a[1] == "tool" && a.size() > 2)
            {
                static const char* names[] = { "paint", "box", "fill", "erase", "picker", "select", "move" };
                tp.SetTool(TilePalettePanel::Tool::None);
                for (int i = 0; i < 7; ++i)
                    if (a[2] == names[i]) tp.SetTool((TilePalettePanel::Tool)i);
                return true;
            }
            // tile brush_type <default|line|random|gameobject|group|prefab> | rotate <quarter turns, + counter-clockwise> | flip <x|y>
            //      | active <name|none> | focus <none|tilemap|grid> | select <x0> <y0> <x1> <y1> | move_selection <dx> <dy>
            //      | delete_selection | copy_selection | expect_transform <x> <y> <t> | expect_color <x> <y> <r> | expect_stamp <n>
            //      | random <tile> <weight> ... | gameobject <prefab> | prefabs <prefab> ... | group <gap> <limit>
            //      | tile_flag <i> <lock_color|lock_transform|sprite_collider|gameobject> <value> | pick_save <name> | pick_apply <i>
            //      | pick_palette_box <x0> <y0> <x1> <y1> | expect_objects <n> | color <r> <g> <b> <a>
            if (a[1] == "brush_type" && a.size() > 2)
            {
                static const char* names[] = { "default", "line", "random", "gameobject", "group", "prefab" };
                for (int i = 0; i < 6; ++i)
                    if (a[2] == names[i]) { tp.SetBrushType((TilePalettePanel::BrushType)i); return true; }
                err = "unknown brush type " + a[2];
                return false;
            }
            if (a[1] == "rotate" && a.size() > 2) { tp.RotateBrush(I(2)); return true; }
            if (a[1] == "flip" && a.size() > 2) { tp.FlipBrush(a[2] == "y"); return true; }
            if (a[1] == "focus" && a.size() > 2)
            {
                tp.SetFocusMode(a[2] == "tilemap" ? TilePalettePanel::FocusMode::Tilemap : a[2] == "grid" ? TilePalettePanel::FocusMode::Grid
                                                                                                          : TilePalettePanel::FocusMode::None);
                return true;
            }
            if (a[1] == "color" && a.size() > 5)
            {
                tp.PaintColor() = glm::vec4(std::stof(a[2]), std::stof(a[3]), std::stof(a[4]), std::stof(a[5]));
                return true;
            }
            if (a[1] == "random" && a.size() > 3)
            {
                std::vector<std::pair<int, float>> tiles;
                for (size_t i = 2; i + 1 < a.size(); i += 2)
                    tiles.push_back({ std::atoi(a[i].c_str()), std::stof(a[i + 1]) });
                tp.SetRandomTiles(tiles);
                return true;
            }
            if (a[1] == "gameobject" && a.size() > 2) { tp.SetGameObjectPrefab(a[2]); return true; }
            if (a[1] == "prefabs" && a.size() > 2) { tp.SetPrefabs(std::vector<std::string>(a.begin() + 2, a.end())); return true; }
            if (a[1] == "group" && a.size() > 3) { tp.SetGroupSettings(I(2), I(3)); return true; }
            if (a[1] == "pick_save" && a.size() > 2) { tp.SaveBrushPick(a[2]); return true; }
            if (a[1] == "pick_apply" && a.size() > 2)
            {
                if (!tp.ApplyBrushPick(I(2))) { err = "no brush pick " + a[2]; return false; }
                return true;
            }
            if (a[1] == "pick_palette_box" && a.size() > 5)
            {
                if (!tp.PickPaletteAssetBox({ I(2), I(3) }, { I(4), I(5) })) { err = "nothing in the palette box"; return false; }
                return true;
            }
            if (a[1] == "brush" && a.size() > 2)
            {
                tp.SetBrushSize(I(2));
                if (a.size() > 3) tp.SetSelectedTile(I(3));
                return true;
            }
            if (a[1] == "apply" && a.size() > 3)
            {
                const bool invert = a.back() == "invert";
                glm::ivec2 p0(I(2), I(3));
                glm::ivec2 p1 = a.size() > 5 && a[4] != "invert" ? glm::ivec2(I(4), I(5)) : p0;
                tp.ApplyTool(e, p0, p1, invert);
                return true;
            }
            if (a[1] == "set" && a.size() > 4)
            {
                GridSystem::SetTile(map, { I(2), I(3) }, I(4));
                return true;
            }
            // tile palette <i> autotile <0|1|2> [terrain] | palette <i> texture <path> | template <1|2> <path> | expect_autotile <x> <y> <index>
            if (a[1] == "palette" && a.size() > 4)
            {
                const int i = I(2);
                if (i < 0 || i >= (int)map.Palette.size()) { err = "no palette entry " + a[2]; return false; }
                auto& def = map.Palette[(size_t)i];
                if (a[3] == "autotile") { def.Autotile = I(4); if (a.size() > 5) def.Terrain = I(5); }
                else if (a[3] == "texture") def.Texture = a[4];
                else { err = "palette <i> autotile|texture"; return false; }
                map.Version++;
                return true;
            }
            if (a[1] == "template" && a.size() > 3)
            {
                const std::string path = Project::GetActiveProjectDirectory().empty() ? a[3] : (Project::GetActiveProjectDirectory() / a[3]).string();
                if (!GridSystem::WriteAutotileTemplate(I(2), 32, path)) { err = "template write failed"; return false; }
                Texture2D::ReloadFromDisk(path);
                return true;
            }
            if (a[1] == "expect_autotile" && a.size() > 4)
            {
                const int have = GridSystem::AutotileIndex(map, { I(2), I(3) });
                if (have != I(4)) { err = "autotile (" + a[2] + "," + a[3] + ") = " + std::to_string(have) + ", expected " + a[4]; return false; }
                return true;
            }
            if (a[1] == "expect" && a.size() > 4)
            {
                int t = GridSystem::GetTile(map, { I(2), I(3) });
                if (t != I(4)) { err = "tile (" + a[2] + "," + a[3] + ") = " + std::to_string(t) + ", expected " + a[4]; return false; }
                return true;
            }
            if (a[1] == "expect_count" && a.size() > 2)
            {
                if ((int)map.Cells.size() != I(2)) { err = "tile count " + std::to_string(map.Cells.size()) + " != " + a[2]; return false; }
                return true;
            }
            if (a[1] == "expect_selected" && a.size() > 2)
            {
                if (tp.GetSelectedTile() != I(2)) { err = "selected tile " + std::to_string(tp.GetSelectedTile()) + " != " + a[2]; return false; }
                return true;
            }
            if (a[1] == "expect_hover" && a.size() > 3)
            {
                glm::ivec2 c;
                if (!tp.GetHoverCell(c)) { err = "no hover cell"; return false; }
                if (c != glm::ivec2(I(2), I(3))) { err = "hover cell " + std::to_string(c.x) + "," + std::to_string(c.y) + " != " + a[2] + "," + a[3]; return false; }
                return true;
            }
            if (a[1] == "expect_path" && a.size() > 6)
            {
                auto path = GridSystem::FindPath(g, map, { I(2), I(3) }, { I(4), I(5) });
                std::string cells;
                for (auto& c : path) cells += " " + std::to_string(c.x) + "," + std::to_string(c.y);
                Automation::Report("TILE path(" + std::to_string(path.size()) + "):" + cells);
                bool ok = a[6] == "none" ? path.empty() : (int)path.size() == I(6);
                if (!ok) { err = "path length " + std::to_string(path.size()) + " != " + a[6]; return false; }
                // Consecutive cells must be neighbours
                for (size_t i = 1; i < path.size(); ++i)
                    if (GridSystem::Distance(g, path[i - 1], path[i]) != 1) { err = "path step " + std::to_string(i) + " is not adjacent"; return false; }
                return true;
            }
            if (a[1] == "expect_distance" && a.size() > 6)
            {
                int d = GridSystem::Distance(g, { I(2), I(3) }, { I(4), I(5) });
                if (d != I(6)) { err = "distance " + std::to_string(d) + " != " + a[6]; return false; }
                return true;
            }
            if ((a[1] == "drag" && a.size() > 5) || ((a[1] == "click" || a[1] == "hover") && a.size() > 3))
            {
                ImVec2 s0, s1;
                if (!cellScreen(I(2), I(3), s0)) { err = "cell not visible in the viewport"; return false; }
                if (a[1] == "click") { Automation::QueueMouseClick(s0.x, s0.y); return true; }
                if (a[1] == "hover") { Automation::QueueMouseMove(s0.x, s0.y); return true; }
                if (!cellScreen(I(4), I(5), s1)) { err = "cell not visible in the viewport"; return false; }
                Automation::QueueMouseDrag(s0.x, s0.y, s1.x, s1.y, a.size() > 6 ? I(6) : 16);
                return true;
            }
            if (a[1] == "undo") { tp.Undo(); return true; }
            if (a[1] == "redo") { tp.Redo(); return true; }
            err = "unknown tile command";
            return false;
        });
        Automation::RegisterCommand("prefab", [this](const Args& a, std::string& err) {
            // prefab save <entity> <path> | spawn <path> [x y z] | apply <entity> | revert <entity> | unpack <entity>
            //        | expect_instance <entity> <path-suffix|none> | expect_children <entity> <n> | drop <path> <viewport-x> <viewport-y>
            if (a.size() < 3 || !m_ActiveScene) { err = "prefab save|spawn|apply|revert|unpack|expect_instance|expect_children|drop"; return false; }
            auto find = [this](const std::string& name) {
                Entity found{};
                m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) {
                    if (!found && tag.Tag == name) found = Entity{ id, m_ActiveScene.get() };
                });
                return found;
            };
            if (a[1] == "spawn")
            {
                glm::vec3 at(0.0f);
                if (a.size() >= 6) at = { std::stof(a[3]), std::stof(a[4]), std::stof(a[5]) };
                Entity e = AssetActions::SpawnFromAsset(m_ActiveScene.get(), a[2], {}, &at);
                if (!e) { err = "spawn failed: " + a[2]; return false; }
                SelectEntityEverywhere(e);
                return true;
            }
            if (a[1] == "drop" && a.size() >= 5 && m_ViewportPanel)
            {
                // Tries the Viewport drop point computation (without the UI)
                glm::vec3 at = m_ViewportPanel->DropPointOnGround({ std::stof(a[3]), std::stof(a[4]) });
                Automation::Report("PREFAB drop at " + std::to_string(at.x) + " " + std::to_string(at.y) + " " + std::to_string(at.z));
                Entity e = AssetActions::SpawnFromAsset(m_ActiveScene.get(), a[2], {}, &at);
                if (!e) { err = "drop failed"; return false; }
                SelectEntityEverywhere(e);
                return true;
            }
            Entity e = find(a[2]);
            if (!e) { err = "no entity " + a[2]; return false; }
            if (a[1] == "save" && a.size() > 3)
            {
                if (!PrefabSerializer::Serialize(e, PrefabSerializer::Resolve(a[3]))) { err = "save failed"; return false; }
                if (!e.HasComponent<PrefabInstanceComponent>()) e.AddComponent<PrefabInstanceComponent>();
                e.GetComponent<PrefabInstanceComponent>().Prefab = PrefabSerializer::ToProjectPath(PrefabSerializer::Resolve(a[3]));
                return true;
            }
            if (a[1] == "apply") { if (!PrefabSerializer::ApplyInstance(e)) { err = "apply failed"; return false; } return true; }
            if (a[1] == "expect_overrides" && a.size() > 3)
            {
                const bool want = a[3] == "true" || a[3] == "1";
                const bool got = PrefabSerializer::HasOverrides(e);
                Automation::Report(std::string("OVERRIDES ") + (got ? "true" : "false"));
                if (got != want) { err = std::string("overrides: ") + (got ? "true" : "false"); return false; }
                return true;
            }
            if (a[1] == "revert")
            {
                SelectEntityEverywhere({});
                Entity fresh = PrefabSerializer::RevertInstance(e);
                if (!fresh) { err = "revert failed"; return false; }
                SelectEntityEverywhere(fresh);
                return true;
            }
            if (a[1] == "unpack") { if (e.HasComponent<PrefabInstanceComponent>()) e.RemoveComponent<PrefabInstanceComponent>(); return true; }
            if (a[1] == "expect_instance" && a.size() > 3)
            {
                std::string path = PrefabSerializer::GetPrefabPath(e);
                Automation::Report("PREFAB " + a[2] + " -> " + (path.empty() ? "(none)" : path));
                bool ok = a[3] == "none" ? path.empty()
                                         : path.size() >= a[3].size() && path.compare(path.size() - a[3].size(), a[3].size(), a[3]) == 0;
                if (!ok) { err = "prefab path '" + path + "'"; return false; }
                return true;
            }
            if (a[1] == "expect_children" && a.size() > 3)
            {
                // The number of entities in the whole subtree (the root excluded)
                std::function<int(Entity)> count = [&](Entity x) { int n = 0; for (Entity c : x.GetChildren()) n += 1 + count(c); return n; };
                int n = count(e);
                if (n != std::atoi(a[3].c_str())) { err = "descendants " + std::to_string(n) + " != " + a[3]; return false; }
                return true;
            }
            err = "unknown prefab command";
            return false;
        });
        Automation::RegisterCommand("texture", [this](const Args& a, std::string& err) {
            // texture select <path> | set <path> <key> <value> [<key> <value>...] (+ apply)
            //         | expect <path> <mips|width|height|format|filter|mipfilter|memory_kb_below> <value>
            if (a.size() < 3) { err = "texture select|set|expect <path> ..."; return false; }
            std::filesystem::path path = a[2];
            if (path.is_relative() && Project::GetActive()) path = Project::GetActiveProjectDirectory() / path;
            if (!std::filesystem::exists(path)) { err = "no texture " + path.string(); return false; }
            const std::string p = path.string();
            if (a[1] == "select")
            {
                EditorState::Get().SelectAsset(p);
                m_ShowInspector = true;
                return true;
            }
            if (a[1] == "set")
            {
                TextureImportSettings s;
                TextureImportSettings::Load(p, s);
                for (size_t i = 3; i + 1 < a.size(); i += 2)
                {
                    const std::string& k = a[i];
                    const std::string& v = a[i + 1];
                    if (k == "type") s = TextureImportSettings::DefaultsFor(v == "normal" ? TextureType::NormalMap : v == "sprite" ? TextureType::Sprite
                                                                          : v == "ui" ? TextureType::UI : TextureType::Default);
                    else if (k == "filter") s.Filter = v == "point" ? TextureFilter::Point : v == "bilinear" ? TextureFilter::Bilinear : TextureFilter::Trilinear;
                    else if (k == "wrap") s.Wrap = v == "clamp" ? TextureWrap::Clamp : v == "mirror" ? TextureWrap::Mirror : TextureWrap::Repeat;
                    else if (k == "mipmaps") s.Mipmaps = v == "true" || v == "1";
                    else if (k == "mipfilter") s.MipFilter = v == "kaiser" ? MipmapFilter::Kaiser : MipmapFilter::Box;
                    else if (k == "aniso") s.Anisotropy = std::atoi(v.c_str());
                    else if (k == "maxsize") s.MaxSize = std::atoi(v.c_str());
                    else if (k == "normal") s.NormalFromGrayscale = v == "true" || v == "1";
                    else if (k == "bump") s.Bumpiness = (float)std::atof(v.c_str());
                    else if (k == "spritemode") s.SpriteMode = v == "multiple" ? SpriteImportMode::Multiple : v == "polygon" ? SpriteImportMode::Polygon : SpriteImportMode::Single;
                    else if (k == "sides") s.PolygonSides = std::atoi(v.c_str());
                    else if (k == "mesh") s.TightMesh = v != "fullrect";
                    else if (k == "extrude") s.ExtrudeEdges = std::atoi(v.c_str());
                    else if (k == "physics") s.GeneratePhysicsShape = v == "true" || v == "1";
                    else if (k == "shape") s.Shape = v == "cube" ? TextureShape::Cube : TextureShape::Texture2D;
                    else if (k == "resize") s.Resize = v == "bilinear" ? TextureResizeAlgorithm::Bilinear : TextureResizeAlgorithm::Mitchell;
                    else if (k == "format") s.Format = v == "rgba32" ? TextureFormatChoice::RGBA32 : v == "rgb24" ? TextureFormatChoice::RGB24 : v == "r8" ? TextureFormatChoice::R8 : TextureFormatChoice::Automatic;
                    else if (k == "compression") s.Compression = v == "low" ? TextureCompression::LowQuality : v == "normal" ? TextureCompression::NormalQuality : v == "high" ? TextureCompression::HighQuality : TextureCompression::None;
                    else if (k == "crunch") s.UseCrunch = v == "true" || v == "1";
                    else if (k == "crunch_quality") s.CrunchQuality = std::atoi(v.c_str());
                    else if (k == "readwrite") s.ReadWrite = v == "true" || v == "1";
                    else if (k == "pc_maxsize") { s.Platforms[0].Override = true; s.Platforms[0].MaxSize = std::atoi(v.c_str()); }
                    else { err = "unknown key " + k; return false; }
                }
                if (!s.Save(p)) { err = "cannot write meta"; return false; }
                AssetInspector::ApplyImportSideEffects(p, s);
                Texture2D::ReloadFromDisk(p);
                AssetInspector::Invalidate();
                return true;
            }
            if (a[1] == "expect" && a.size() > 4)
            {
                auto tex = Texture2D::Create(p);
                if (!tex) { err = "texture failed to load"; return false; }
                std::string got;
                const std::string& k = a[3];
                if (k == "mips") got = std::to_string(tex->GetMipLevels());
                else if (k == "width") got = std::to_string(tex->GetWidth());
                else if (k == "height") got = std::to_string(tex->GetHeight());
                else if (k == "format") got = tex->GetFormatName();
                else if (k == "filter") got = TextureImportSettings::FilterName(tex->GetImportSettings().Filter);
                else if (k == "mipfilter") got = tex->GetImportSettings().MipFilter == MipmapFilter::Kaiser ? "Kaiser" : "Box";
                else if (k == "memory_kb_below")
                {
                    uint64_t kb = tex->GetMemoryBytes() / 1024;
                    Automation::Report("TEXTURE " + a[2] + " memory_kb=" + std::to_string(kb));
                    if (kb >= (uint64_t)std::atoll(a[4].c_str())) { err = "memory " + std::to_string(kb) + " KB"; return false; }
                    return true;
                }
                else { err = "unknown property " + k; return false; }
                Automation::Report("TEXTURE " + a[2] + " " + k + "=" + got);
                if (got != a[4]) { err = k + " is " + got; return false; }
                return true;
            }
            err = "unknown texture command";
            return false;
        });
        // file_move <source> <target> [nometa]: a move outside the editor (a file manager, git mv); the .meta side file moves
        // too
        Automation::RegisterCommand("file_move", [](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "file_move <from> <to> [nometa]"; return false; }
            auto abs = [](const std::string& p) {
                std::filesystem::path x(p);
                return (x.is_relative() && Project::GetActive() ? Project::GetActiveProjectDirectory() / x : x);
            };
            std::error_code ec;
            const auto from = abs(a[1]), to = abs(a[2]);
            std::filesystem::create_directories(to.parent_path(), ec);
            std::filesystem::rename(from, to, ec);
            if (ec) { err = ec.message(); return false; }
            if (!(a.size() > 3 && a[3] == "nometa") && std::filesystem::exists(from.string() + ".meta", ec))
                std::filesystem::rename(from.string() + ".meta", to.string() + ".meta", ec);
            return true;
        });
        Automation::RegisterCommand("open_scene", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "open_scene <path>"; return false; }
            std::filesystem::path path = a[1];
            if (path.is_relative() && Project::GetActive()) path = Project::GetActiveProjectDirectory() / path;
            if (!std::filesystem::exists(path)) { err = "no scene " + path.string(); return false; }
            if (!OpenScene(path)) { err = "failed to open " + path.string(); return false; }
            return true;
        });
        Automation::RegisterCommand("undo", [this](const Args&, std::string&) { PerformUndo(); return true; });
        Automation::RegisterCommand("redo", [this](const Args&, std::string&) { PerformRedo(); return true; });
        Automation::RegisterCommand("expect_entities", [this](const Args& a, std::string& err) {
            // expect_entities <n> [name-prefix]: the number of entities in the scene (matching the
            // prefix)
            if (a.size() < 2 || !m_ActiveScene) { err = "expect_entities <n> [prefix]"; return false; }
            int n = 0;
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto, auto& tag) {
                if (a.size() < 3 || tag.Tag.rfind(a[2], 0) == 0) ++n;
            });
            Automation::Report("ENTITIES " + std::to_string(n));
            if (n != std::atoi(a[1].c_str())) { err = "entity count " + std::to_string(n) + " != " + a[1]; return false; }
            return true;
        });
        Automation::RegisterCommand("addon", [this](const Args& a, std::string& err) {
            // addon list | reload | install|uninstall|enable|disable <id> | create <name> | invoke <id> <method>
            //       | button <id> <label> | insert <id> <name> | open_panel <id> <title>
            //       | expect_loaded <id> | expect_error <id> <none|substring> | expect_counts <id> <menu> <buttons> <panels>
            if (a.size() < 2) { err = "addon list|reload|install|uninstall|uninstall_all|enable|disable|create|invoke|button|insert|open_panel|expect_*"; return false; }
            auto& host = AddonHost::Get();
            const std::string& cmd = a[1];
            if (cmd == "list")
            {
                for (auto& m : AddonManager::GetCatalog()) Automation::Report("ADDON catalog " + m.Id + " " + m.Version);
                for (auto& m : AddonManager::GetInstalled())
                    Automation::Report("ADDON installed " + m.Id + (AddonManager::IsEnabled(m.Id) ? " enabled" : " disabled"));
                return true;
            }
            if (cmd == "reload") { host.ReloadAll(); return true; }
            if (cmd == "uninstall_all")
            {
                // addon uninstall_all [IDs to keep...]: makes the tests independent of previously installed addons
                std::vector<std::string> ids;
                for (auto& m : AddonManager::GetInstalled())
                    if (std::find(a.begin() + 2, a.end(), m.Id) == a.end()) ids.push_back(m.Id);
                std::string error;
                for (auto& id : ids)
                    if (!AddonManager::Uninstall(id, &error)) { err = error; return false; }
                host.ReloadAll();
                Automation::Report("ADDON uninstalled " + std::to_string(ids.size()));
                return true;
            }
            if (a.size() < 3) { err = "missing id"; return false; }
            const std::string& id = a[2];
            std::string error;
            if (cmd == "install") { if (!AddonManager::Install(id, &error)) { err = error; return false; } host.ReloadAll(); return true; }
            if (cmd == "uninstall") { if (!AddonManager::Uninstall(id, &error)) { err = error; return false; } host.ReloadAll(); return true; }
            if (cmd == "enable" || cmd == "disable") { AddonManager::SetEnabled(id, cmd == "enable"); host.ReloadAll(); return true; }
            if (cmd == "create")
            {
                std::string name;
                for (size_t i = 2; i < a.size(); ++i) name += (i > 2 ? " " : "") + a[i];
                std::string newId;
                if (!AddonManager::CreateNew(name, &newId, &error)) { err = error; return false; }
                Automation::Report("ADDON created " + newId);
                host.ReloadAll();
                return true;
            }
            AddonHost::Instance* inst = host.FindInstance(id);
            if (cmd == "expect_unloaded")
            {
                if (inst && inst->Loaded) { err = id + " is still loaded"; return false; }
                return true;
            }
            if (cmd == "expect_loaded")
            {
                if (!inst || !inst->Loaded) { err = id + " not loaded" + (inst ? ": " + inst->Error : std::string()); return false; }
                return true;
            }
            if (!inst) { err = "addon " + id + " is not enabled/installed"; return false; }
            if (cmd == "expect_error" && a.size() > 3)
            {
                Automation::Report("ADDON " + id + " error='" + inst->Error + "'");
                bool ok = a[3] == "none" ? inst->Error.empty() : inst->Error.find(a[3]) != std::string::npos;
                if (!ok) { err = "error is '" + inst->Error + "'"; return false; }
                return true;
            }
            if (cmd == "expect_counts" && a.size() > 5)
            {
                int menu = (int)inst->Menu.size(), buttons = (int)inst->Buttons.size(), panels = (int)inst->Panels.size();
                Automation::Report("ADDON " + id + " menu=" + std::to_string(menu) + " buttons=" + std::to_string(buttons) + " panels=" + std::to_string(panels));
                if (menu != std::atoi(a[3].c_str()) || buttons != std::atoi(a[4].c_str()) || panels != std::atoi(a[5].c_str()))
                {
                    err = "counts differ";
                    return false;
                }
                return true;
            }
            if (cmd == "invoke" && a.size() > 3)
            {
                if (!host.Invoke(id, a[3])) { err = "invoke failed: " + inst->Error; return false; }
                return true;
            }
            // addon set <id> <field> <int|float|bool|string> <value> | addon expect <id> <field> <value | >N | <N>
            if ((cmd == "set" && a.size() > 5) || (cmd == "expect" && a.size() > 4))
            {
                if (!inst->Loaded || !inst->VM) { err = "addon not loaded"; return false; }
                if (cmd == "set")
                {
                    CQS::Value v;
                    if (a[4] == "int") v = CQS::Value::MakeInt(std::atoll(a[5].c_str()));
                    else if (a[4] == "float") v = CQS::Value::MakeFloat(std::atof(a[5].c_str()));
                    else if (a[4] == "bool") v = CQS::Value::MakeBool(a[5] == "true");
                    else v = inst->VM->MakeStringValue(std::string(a[5]));
                    if (!inst->VM->SetProperty(inst->Object, a[3], v, nullptr)) { inst->VM->TakeException(); err = "no field " + a[3]; return false; }
                    return true;
                }
                CQS::Value slot = inst->Object;
                if (!inst->VM->GetProperty(&slot, a[3], nullptr)) { inst->VM->TakeException(); err = "no field " + a[3]; return false; }
                std::string got = slot.ToString();
                Automation::Report("ADDON " + id + "." + a[3] + " = " + got);
                if (!a[4].empty() && (a[4][0] == '>' || a[4][0] == '<'))
                {
                    double want = std::atof(a[4].c_str() + 1);
                    bool ok = a[4][0] == '>' ? slot.ToNumber() > want : slot.ToNumber() < want;
                    if (!ok) { err = "got " + got; return false; }
                    return true;
                }
                if (got != a[4]) { err = "got " + got; return false; }
                return true;
            }
            if (cmd == "button" && a.size() > 3)
            {
                for (auto& b : inst->Buttons)
                    if (b.Label == a[3]) { host.Run(*inst, b.Method, b.Label); return inst->Error.empty(); }
                err = "no button " + a[3];
                return false;
            }
            if (cmd == "insert" && a.size() > 3)
            {
                for (auto& ins : inst->Manifest.Inserts)
                    if (ins.Name == a[3])
                    {
                        Entity e = SpawnAddonInsert(inst->Manifest, ins);
                        if (!e) { err = "insert failed"; return false; }
                        SelectEntityEverywhere(e);
                        return true;
                    }
                err = "no insert " + a[3];
                return false;
            }
            if (cmd == "open_panel" && a.size() > 3)
            {
                std::string title;
                for (size_t i = 3; i < a.size(); ++i) title += (i > 3 ? " " : "") + a[i];
                if (!host.OpenPanel(id, title)) { err = "no panel " + title; return false; }
                return true;
            }
            err = "unknown addon command";
            return false;
        });
        // create_search <text> expect <n|>=n> [first <menu path>]: the entries the Create menu search finds (248)
        Automation::RegisterCommand("create_search", [](const Args& a, std::string& err) {
            size_t k = 1;
            std::string q;
            for (; k < a.size() && a[k] != "expect"; ++k) q += (q.empty() ? "" : " ") + a[k];
            const auto found = HierarchyPanel::SearchCreateEntries(q);
            std::string list;
            for (size_t i = 0; i < found.size() && i < 8; ++i) list += (i ? " | " : "") + found[i];
            Automation::Report("create_search '" + q + "': " + std::to_string(found.size()) + " (" + list + ")");
            if (k + 1 < a.size())
            {
                const std::string want = a[k + 1];
                const bool atLeast = want.rfind(">=", 0) == 0;
                const int n = std::atoi(want.c_str() + (atLeast ? 2 : 0));
                if (atLeast ? (int)found.size() < n : (int)found.size() != n) { err = "found " + std::to_string(found.size()) + ", want " + want; return false; }
                if (k + 3 < a.size() && a[k + 2] == "first")
                {
                    std::string first;
                    for (size_t i = k + 3; i < a.size(); ++i) first += (i > k + 3 ? " " : "") + a[i];
                    if (found.empty() || found[0] != first) { err = "first result '" + (found.empty() ? std::string() : found[0]) + "', want '" + first + "'"; return false; }
                }
            }
            return true;
        });
        // game_view_mode expect <Lit|Wireframe|Unlit|Lighting Only>: the F1-F4 view mode while playing
        // (266)
        Automation::RegisterCommand("game_view_mode", [](const Args& a, std::string& err) {
            const std::string got = GameViewModes::Name(GameViewModes::Current());
            Automation::Report("game view mode: " + got);
            if (a.size() > 2 && a[1] == "expect")
            {
                std::string want;
                for (size_t i = 2; i < a.size(); ++i) want += (i > 2 ? " " : "") + a[i];
                if (want != got) { err = "view mode is " + got + ", want " + want; return false; }
            }
            return true;
        });
        // layout reset | dock <window> toolbar | expect_not_in_toolbar <window> | expect_visible <window> | expect_width <window> <min> <max> | expect_whole_item <window> <item>: the layout (247)
        Automation::RegisterCommand("layout", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "layout reset | dock <window> toolbar | expect_not_in_toolbar <window> | expect_visible <window> | expect_width <window> <min> <max> | expect_whole_item <window> <item>"; return false; }
            if (a[1] == "reset") { m_ResetLayout = true; return true; }
            if (a.size() < 3) { err = "layout " + a[1] + " <window>"; return false; }
            if (a[1] == "expect_width" && a.size() > 4)   // expect_width <window> <min> <max>
            {
                const ImGuiWindow* window = ImGui::FindWindowByName(a[2].c_str());
                const float width = window ? window->Size.x : 0.0f;
                if (width >= std::stof(a[3]) && width <= std::stof(a[4])) return true;
                err = "'" + a[2] + "' is " + std::to_string((int)width) + " pixels wide";
                return false;
            }
            if (a[1] == "expect_whole_item" && a.size() > 3)
            {
                // The item is drawn completely inside the window (or child window) whose name contains the text
                for (ImGuiWindow* c : GImGui->Windows)
                {
                    if (!c->WasActive || !std::strstr(c->Name, a[2].c_str()))
                        continue;
                    const auto* item = CQAutomation::FindItem(a[3].c_str(), a[2].c_str(), 0);
                    if (!item) { err = "no item " + a[3] + " in " + a[2]; return false; }
                    const ImRect clip = c->InnerClipRect;
                    Automation::Report("layout " + a[3] + " " + std::to_string((int)item->Min.x) + " - " + std::to_string((int)item->Max.x) + ", " + a[2] + " " +
                                       std::to_string((int)clip.Min.x) + " - " + std::to_string((int)clip.Max.x));
                    if (item->Min.x < clip.Min.x - 0.5f || item->Max.x > clip.Max.x + 0.5f) { err = a[3] + " is cut off"; return false; }
                    return true;
                }
                err = "no window " + a[2];
                return false;
            }
            ImGuiWindow* w = ImGui::FindWindowByName(a[2].c_str());
            if (!w) w = ImGui::FindWindowByName(("###" + a[2]).c_str());
            if (!w) { err = "no window " + a[2]; return false; }
            if (a[1] == "dock" && a.size() > 3 && a[3] == "toolbar")
            {
                // Imitates an old / broken layout: forces the window into the ribbon pane
                if (!m_ToolbarDockId) { err = "no toolbar dock node"; return false; }
                ImGui::DockBuilderDockWindow(w->Name, m_ToolbarDockId);
                return true;
            }
            if (a[1] == "expect_not_in_toolbar")
            {
                Automation::Report(std::string("layout ") + w->Name + " dock " + std::to_string(w->DockId) + " toolbar " + std::to_string(m_ToolbarDockId));
                if (w->DockId == m_ToolbarDockId) { err = std::string(w->Name) + " is in the toolbar"; return false; }
                return true;
            }
            if (a[1] == "expect_visible")
            {
                const bool visible = w->WasActive && !w->Hidden && (!w->DockIsActive || (w->DockNode && w->DockNode->VisibleWindow == w)) && w->Size.x > 50 && w->Size.y > 50;
                Automation::Report(std::string("layout ") + w->Name + (visible ? " visible" : " NOT visible") + " size " + std::to_string((int)w->Size.x) + "x" + std::to_string((int)w->Size.y));
                if (!visible) { err = std::string(w->Name) + " is not visible"; return false; }
                return true;
            }
            err = "unknown layout command";
            return false;
        });
        Automation::RegisterCommand("create_primitive", [this](const Args& a, std::string& err) {
            // create_primitive <cube|sphere|plane|cylinder> <name> <x> <y> <z> [dynamic|static]
            if (a.size() < 6 || !m_ActiveScene) { err = "create_primitive <type> <name> <x> <y> <z> [dynamic|static]"; return false; }
            Entity e = m_ActiveScene->CreateEntity(a[2]);
            auto& mr = e.AddComponent<MeshRendererComponent>();
            mr.Type = a[1] == "sphere" ? MeshType::Sphere : a[1] == "plane" ? MeshType::Plane : a[1] == "cylinder" ? MeshType::Cylinder : MeshType::Cube;
            e.GetComponent<TransformComponent>().Position = { std::stof(a[3]), std::stof(a[4]), std::stof(a[5]) };
            if (a.size() > 6)
            {
                if (mr.Type == MeshType::Sphere) e.AddComponent<SphereColliderComponent>();
                else e.AddComponent<BoxColliderComponent>();
                auto& rb = e.AddComponent<RigidbodyComponent>();
                rb.Type = a[6] == "dynamic" ? RigidbodyComponent::BodyType::Dynamic : RigidbodyComponent::BodyType::Static;
            }
            return true;
        });
        auto findByName = [this](const std::string& name) {
            Entity found{};
            if (m_ActiveScene)
                m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) {
                    if (!found && tag.Tag == name) found = Entity{ id, m_ActiveScene.get() };
                });
            return found;
        };
        Automation::RegisterCommand("comp", [this, findByName](const Args& a, std::string& err) {
            // comp add|remove <entity> <component> | comp set <entity> <component> <field> <value...> | comp data <entity> <component> "<yaml>"
            // comp expect <entity> <component> <field> <value | >N | <N>
            if (a.size() < 4 || !m_ActiveScene) { err = "comp add|remove|set|expect <entity> <component> ..."; return false; }
            Entity e = findByName(a[2]);
            if (!e) { err = "no entity " + a[2]; return false; }
            ComponentInfo* info = ComponentRegistry::Find(a[3]);
            if (!info) { err = "unknown component " + a[3]; return false; }
            if (a[1] == "add") { ComponentRegistry::AddWithRequirements(*info, e); return true; }
            if (a[1] == "remove") { if (info->Has(e)) info->Remove(e); return true; }
            // comp data <entity> <component> "<YAML>": the component's list data (CustomData: the Resource Preloader resources, the
            // Shader Globals Override values ...) with inline YAML
            if (a[1] == "data" && a.size() > 4)
            {
                if (!info->Has(e) || !info->CustomDeserialize) { err = "no custom data on " + a[3]; return false; }
                try { info->CustomDeserialize(YAML::Load(a[4]), info->Get(e)); }
                catch (const std::exception& ex) { err = std::string("yaml: ") + ex.what(); return false; }
                return true;
            }
            if (a[1] == "expect_has" && a.size() > 4)
            {
                bool want = a[4] == "true" || a[4] == "1";
                if (info->Has(e) != want) { err = a[2] + (want ? " has no " : " still has ") + info->Name; return false; }
                return true;
            }
            if (!info->Has(e)) { err = a[2] + " has no " + info->Name; return false; }
            if (a.size() < 5) { err = "missing field"; return false; }
            // comp action <entity> <component> <button label>: presses an Inspector button (Action)
            if (a[1] == "action")
            {
                std::string label;
                for (size_t i = 4; i < a.size(); ++i) label += (i > 4 ? " " : "") + a[i];
                for (const auto& field : info->Fields)
                    if (field.Action && field.Label == label) { field.Action(e, info->Get(e)); return true; }
                err = "no action " + label;
                return false;
            }
            const ComponentField* f = ComponentRegistry::FindField(*info, a[4]);
            if (!f) { err = "unknown field " + a[4]; return false; }
            std::string value;
            for (size_t i = 5; i < a.size(); ++i) value += (i > 5 ? " " : "") + a[i];
            if (a[1] == "set")
            {
                // An entity reference by name: @Name
                if (f->Kind == FieldKind::EntityRef && !value.empty() && value[0] == '@')
                {
                    Entity ref = findByName(value.substr(1));
                    if (!ref) { err = "no entity " + value.substr(1); return false; }
                    value = std::to_string((uint64_t)ref.GetComponent<IDComponent>().ID);
                }
                if (!ComponentRegistry::FieldFromString(*f, info->Get(e), value)) { err = "bad value '" + value + "'"; return false; }
                if (auto* w = m_ActiveScene->GetPhysicsWorld3D()) w->MarkDirty(e);
                return true;
            }
            if (a[1] == "expect")
            {
                if (f->Kind == FieldKind::EntityRef && !value.empty() && value[0] == '@')
                {
                    Entity ref = findByName(value.substr(1));
                    if (!ref) { err = "no entity " + value.substr(1); return false; }
                    value = std::to_string((uint64_t)ref.GetComponent<IDComponent>().ID);
                }
                std::string got = ComponentRegistry::FieldToString(*f, info->Get(e));
                Automation::Report("COMP " + a[2] + "." + info->ScriptName + "." + f->Name + " = " + got);
                if (!value.empty() && (value[0] == '>' || value[0] == '<'))
                {
                    double want = std::atof(value.c_str() + 1), have = std::atof(got.c_str());
                    if (value[0] == '>' ? !(have > want) : !(have < want)) { err = "got " + got; return false; }
                    return true;
                }
                // "~x y z": an approximate per-component comparison (0.01)
                if (!value.empty() && value[0] == '~')
                {
                    std::istringstream want(value.substr(1)), have(got);
                    std::string gotNorm = got;
                    std::replace(gotNorm.begin(), gotNorm.end(), ',', ' ');
                    have.str(gotNorm);
                    float w, h;
                    int n = 0;
                    while (want >> w)
                    {
                        if (!(have >> h) || std::fabs(w - h) > 0.01f) { err = "got " + got; return false; }
                        ++n;
                    }
                    if (n == 0) { err = "bad expected value"; return false; }
                    return true;
                }
                // Asset paths are resolved as absolute: the expected path is accepted as a suffix
                // too
                // Asset paths are compared independent of the separator (on Windows the full path
                // contains '\\')
                if (f->Kind == FieldKind::Asset)
                    std::replace(got.begin(), got.end(), '\\', '/');
                bool assetSuffix = f->Kind == FieldKind::Asset && !value.empty() && got.size() > value.size() &&
                                   got.compare(got.size() - value.size(), value.size(), value) == 0 && got[got.size() - value.size() - 1] == '/';
                if (got != value && !assetSuffix) { err = "got " + got; return false; }
                return true;
            }
            err = "unknown comp command";
            return false;
        });
        // navmesh_bake: the navigation mesh of the edited scene is baked (like the Bake NavMesh button in the
        // Navigation window)
        Automation::RegisterCommand("navmesh_bake", [this](const Args&, std::string& err) {
            if (!m_EditorScene) { err = "no editor scene"; return false; }
            NavAgents::Bake(*m_EditorScene);
            return true;
        });
        // native_dialog expect <longest interval ms> <minimum duration ms>: while the last system dialog (375) was open the editor's window
        // events were processed at most this far apart (the compositor's liveness ping was answered) and the dialog stayed open at least this
        // long
        Automation::RegisterCommand("native_dialog", [](const Args& a, std::string& err) {
            if (a.size() < 4 || a[1] != "expect") { err = "native_dialog expect <maxGapMs> <minOpenMs>"; return false; }
            const NativeDialog::Stats st = NativeDialog::LastStats();
            char line[160];
            std::snprintf(line, sizeof(line), "NATIVE_DIALOG count %u open %.0f ms pumps %llu max_gap %.0f ms", st.Dialogs, st.Seconds * 1000.0,
                          (unsigned long long)st.Pumps, st.MaxGap * 1000.0);
            Automation::Report(line);
            if (st.Dialogs == 0) { err = "no native dialog was opened"; return false; }
            if (st.MaxGap * 1000.0 > std::stod(a[2]) * Automation::SlowMachine()) { err = std::string("window events not processed often enough: ") + line; return false; }
            if (st.Seconds * 1000.0 < std::stod(a[3])) { err = std::string("dialog closed too early: ") + line; return false; }
            return true;
        });
        Automation::RegisterCommand("entity", [this, findByName](const Args& a, std::string& err) {
            // entity create <name> [x y z] | parent <child> <parent> | scale <name> x y z | rotate <name> x y z | move <name> x y z | tag <name> <tag>
            if (a.size() < 3 || !m_ActiveScene) { err = "entity create|parent|scale|rotate|move ..."; return false; }
            if (a[1] == "create")
            {
                Entity e = m_ActiveScene->CreateEntity(a[2]);
                if (a.size() >= 6) e.GetComponent<TransformComponent>().Position = { std::stof(a[3]), std::stof(a[4]), std::stof(a[5]) };
                return true;
            }
            Entity e = findByName(a[2]);
            if (!e) { err = "no entity " + a[2]; return false; }
            // entity report <name>: its position, rotation (degrees) and physics body are reported (356: a standing crate wiggling
            // while playing)
            if (a[1] == "report")
            {
                const auto& tc = e.GetComponent<TransformComponent>();
                const glm::vec3 r = glm::degrees(tc.Rotation);
                char line[256];
                std::snprintf(line, sizeof(line), "ENTITY %s pos %.5f %.5f %.5f rot %.4f %.4f %.4f rb %d", a[2].c_str(), tc.Position.x, tc.Position.y, tc.Position.z,
                              r.x, r.y, r.z, e.HasComponent<RigidbodyComponent>() ? 1 : 0);
                Automation::Report(line);
                return true;
            }
            if (a[1] == "tag" && a.size() > 3)
            {
                e.GetComponent<TagComponent>().GameTag = a[3];
                return true;
            }
            if (a[1] == "parent" && a.size() > 3)
            {
                Entity p = findByName(a[3]);
                if (!p) { err = "no entity " + a[3]; return false; }
                m_ActiveScene->SetEntityParent(e, p);
                return true;
            }
            if (a[1] == "rename" && a.size() > 3)
            {
                e.GetComponent<TagComponent>().Tag = a[3];
                return true;
            }
            if (a[1] == "duplicate")
            {
                Entity copy = m_ActiveScene->DuplicateEntity(e, a.size() > 3 ? a[3] : std::string());
                if (!copy) { err = "duplicate failed"; return false; }
                SelectEntityEverywhere(copy);
                return true;
            }
            // entity static <name> <true|false>: Static in the Inspector (takes part in baking)
            if (a[1] == "static" && a.size() > 3)
            {
                Entity target = findByName(a[2]);
                if (!target) { err = "entity '" + a[2] + "' not found"; return false; }
                target.GetComponent<TagComponent>().IsStatic = a[3] == "true" || a[3] == "1";
                return true;
            }
            if (a[1] == "delete")
            {
                SelectEntityEverywhere({});
                m_ActiveScene->DestroyEntity(e);
                return true;
            }
            if (a[1] == "expect_active" && a.size() > 3)
            {
                const bool want = a[3] == "true" || a[3] == "1";
                const bool active = m_ActiveScene->IsEntityActive((entt::entity)e);
                if (active != want) { err = a[2] + (active ? " is active" : " is inactive"); return false; }
                return true;
            }
            if (a.size() < 6) { err = "need x y z"; return false; }
            glm::vec3 v(std::stof(a[3]), std::stof(a[4]), std::stof(a[5]));
            auto& tc = e.GetComponent<TransformComponent>();
            if (a[1] == "scale") tc.Scale = v;
            else if (a[1] == "rotate") tc.Rotation = glm::radians(v);
            else if (a[1] == "move") tc.Position = v;
            else { err = "unknown entity command"; return false; }
            return true;
        });
        Automation::RegisterCommand("projsettings", [this](const Args& a, std::string& err) {
            // projsettings set <key> <value> | expect <key> <value> | order <Class> <n> | save | reload
            // keys: quality.level, quality.fps, quality.aa, audio.volume, audio.doppler, nav.cost.<i>, nav.name.<i>,
            //             editor.mode, editor.newscene, graphics.tonemapper, input.custom, streaming.enabled, streaming.allcameras,
            //             streaming.budget, streaming.maxreduction
            if (a.size() < 2) { err = "projsettings set|expect|order|save|reload|reset|newscene ..."; return false; }
            auto& q = ProjectSettings::Quality();
            auto& au = ProjectSettings::Audio();
            auto& nav = ProjectSettings::Navigation();
            auto& ed = ProjectSettings::Editor();
            auto get = [&](const std::string& key, std::string& out) -> bool {
                char buf[64];
                if (key == "quality.level") out = std::to_string(q.Level);
                else if (key == "quality.fps") out = std::to_string(q.TargetFrameRate);
                else if (key == "quality.aa") out = std::to_string(QualitySettings::GetPreset().AntiAliasing);
                else if (key == "audio.volume") { std::snprintf(buf, sizeof(buf), "%g", au.GlobalVolume); out = buf; }
                else if (key == "audio.doppler") { std::snprintf(buf, sizeof(buf), "%g", au.DopplerFactor); out = buf; }
                else if (key.rfind("nav.cost.", 0) == 0) { std::snprintf(buf, sizeof(buf), "%g", nav.Areas[(size_t)std::clamp(std::stoi(key.substr(9)), 0, 31)].Cost); out = buf; }
                else if (key.rfind("nav.name.", 0) == 0) out = nav.Areas[(size_t)std::clamp(std::stoi(key.substr(9)), 0, 31)].Name;
                else if (key == "editor.mode") out = std::to_string(ed.DefaultBehaviorMode);
                else if (key == "editor.newscene") out = ed.NewSceneWithCameraAndLight ? "1" : "0";
                else if (key == "graphics.tonemapper") out = std::to_string(ProjectSettings::Graphics().DefaultTonemapper);
                else if (key == "input.custom") out = ProjectSettings::CustomInput() ? "1" : "0";
                else if (key == "streaming.enabled") out = q.Streaming.Enabled ? "1" : "0";
                else if (key == "streaming.allcameras") out = q.Streaming.AddAllCameras ? "1" : "0";
                else if (key == "streaming.budget") { std::snprintf(buf, sizeof(buf), "%g", q.Streaming.MemoryBudgetMB); out = buf; }
                else if (key == "streaming.maxreduction") out = std::to_string(q.Streaming.MaxLevelReduction);
                else if (key == "localization.locale") out = Localization::GetLocale();
                else if (key == "localization.keys") out = std::to_string(Localization::GetKeyCount());
                else return false;
                return true;
            };
            if (a[1] == "set" && a.size() > 3)
            {
                const std::string& k = a[2];
                const std::string& v = a[3];
                if (k == "quality.level") q.Level = std::stoi(v);
                else if (k == "quality.fps") q.TargetFrameRate = std::stoi(v);
                else if (k == "audio.volume") au.GlobalVolume = std::stof(v);
                else if (k == "audio.doppler") au.DopplerFactor = std::stof(v);
                else if (k.rfind("nav.cost.", 0) == 0) nav.Areas[(size_t)std::clamp(std::stoi(k.substr(9)), 0, 31)].Cost = std::stof(v);
                else if (k.rfind("nav.name.", 0) == 0) nav.Areas[(size_t)std::clamp(std::stoi(k.substr(9)), 0, 31)].Name = v;
                else if (k == "editor.mode") ed.DefaultBehaviorMode = std::stoi(v);
                else if (k == "editor.newscene") ed.NewSceneWithCameraAndLight = v == "1" || v == "true";
                else if (k == "graphics.tonemapper") ProjectSettings::Graphics().DefaultTonemapper = std::stoi(v);
                else if (k == "input.custom") ProjectSettings::CustomInput() = v == "1" || v == "true";
                // Texture Streaming (Quality)
                else if (k == "streaming.enabled") q.Streaming.Enabled = v == "1" || v == "true";
                else if (k == "streaming.allcameras") q.Streaming.AddAllCameras = v == "1" || v == "true";
                else if (k == "streaming.budget") q.Streaming.MemoryBudgetMB = std::max(1.0f, std::stof(v));
                else if (k == "streaming.maxreduction") q.Streaming.MaxLevelReduction = std::clamp(std::stoi(v), 0, 7);
                // Autoload: add = <Name>=<project-relative prefab / script>, clear = empty the list
                else if (k == "autoload.add")
                {
                    const size_t eq = v.find('=');
                    if (eq == std::string::npos) { err = "autoload.add <Name>=<path>"; return false; }
                    ProjectSettings::Autoloads().push_back({ v.substr(0, eq), v.substr(eq + 1), true });
                }
                else if (k == "autoload.clear") ProjectSettings::Autoloads().clear();
                // Localization: translations = comma-separated project-relative files; remap =
                // <source>=<language>:<file>
                else if (k.rfind("localization.", 0) == 0)
                {
                    auto& ls = Localization::Settings();
                    auto list = [](const std::string& s) {
                        std::vector<std::string> out;
                        std::string item;
                        for (char c : s + ",")
                        {
                            if (c == ',') { if (!item.empty()) out.push_back(item); item.clear(); }
                            else item += c;
                        }
                        return out;
                    };
                    const bool on = v == "1" || v == "true";
                    if (k == "localization.translations") ls.Translations = list(v);
                    else if (k == "localization.locale") ls.Locale = v == "-" ? std::string() : v;
                    else if (k == "localization.fallback") ls.Fallback = v;
                    else if (k == "localization.test") ls.TestLocale = v == "-" ? std::string() : v;
                    else if (k == "localization.filter") ls.LocaleFilter = v == "-" ? std::vector<std::string>{} : list(v);
                    else if (k == "localization.pseudo") ls.Pseudo.Enabled = on;
                    else if (k == "localization.pseudo.accents") ls.Pseudo.Accents = on;
                    else if (k == "localization.pseudo.doublevowels") ls.Pseudo.DoubleVowels = on;
                    else if (k == "localization.pseudo.fakebidi") ls.Pseudo.FakeBiDi = on;
                    else if (k == "localization.pseudo.override") ls.Pseudo.Override = on;
                    else if (k == "localization.pseudo.expansion") ls.Pseudo.ExpansionRatio = std::stof(v);
                    else if (k == "localization.remap")
                    {
                        const size_t eq = v.find('='), colon = v.find(':', eq == std::string::npos ? 0 : eq);
                        if (eq == std::string::npos || colon == std::string::npos) { err = "remap <resource>=<locale>:<file>"; return false; }
                        const std::string res = v.substr(0, eq), loc = v.substr(eq + 1, colon - eq - 1), file = v.substr(colon + 1);
                        auto it = std::find_if(ls.Remaps.begin(), ls.Remaps.end(), [&](const LocalizationRemap& r) { return r.Resource == res; });
                        if (it == ls.Remaps.end()) { ls.Remaps.push_back({ res, {} }); it = ls.Remaps.end() - 1; }
                        it->Locales.push_back({ loc, file });
                    }
                    else { err = "unknown key " + k; return false; }
                    Localization::PseudolocalizationChanged();
                    Localization::Reload();
                }
                else { err = "unknown key " + k; return false; }
                ProjectSettings::Apply();
                return true;
            }
            if (a[1] == "expect" && a.size() > 3)
            {
                std::string have;
                if (!get(a[2], have)) { err = "unknown key " + a[2]; return false; }
                Automation::Report("PROJSETTING " + a[2] + " = " + have);
                if (have != a[3]) { err = "got " + have; return false; }
                return true;
            }
            if (a[1] == "order" && a.size() > 3)
            {
                auto& order = ProjectSettings::ScriptOrder();
                order.erase(std::remove_if(order.begin(), order.end(), [&](const ScriptOrderEntry& e) { return e.ClassName == a[2]; }), order.end());
                order.push_back({ a[2], std::stoi(a[3]) });
                ProjectSettings::InvalidateScriptOrderCache();
                return true;
            }
            if (a[1] == "save")
            {
                auto project = Project::GetActive();
                if (!project) { err = "no project"; return false; }
                ProjectSerializer serializer(project);
                return serializer.Serialize(Project::GetActiveProjectFile());
            }
            if (a[1] == "reload")
            {
                auto project = Project::GetActive();
                if (!project) { err = "no project"; return false; }
                ProjectSettings::ResetToDefaults();
                ProjectSerializer serializer(project);
                return serializer.Deserialize(Project::GetActiveProjectFile());
            }
            if (a[1] == "newscene")
            {
                RequestNewScene();
                return true;
            }
            if (a[1] == "reset")
            {
                ProjectSettings::ResetToDefaults();
                ProjectSettings::Apply();
                return true;
            }
            err = "unknown projsettings command";
            return false;
        });
        Automation::RegisterCommand("settings_page", [this](const Args& a, std::string& err) {
            // settings_page <page name...>  opens a Project Settings page
            if (a.size() < 2 || !m_ProjectSettingsPanel) { err = "settings_page <name>"; return false; }
            std::string page;
            for (size_t i = 1; i < a.size(); ++i) page += (i > 1 ? " " : "") + a[i];
            m_ShowProjectSettings = true;
            m_ProjectSettingsPanel->SelectPage(page);
            m_PendingFocusWindow = "Project Settings";
            Automation::WaitFrames(2);
            return true;
        });
        Automation::RegisterCommand("phys", [this](const Args& a, std::string& err) {
            // phys backend <jolt|mujoco> | expect_backend <name> | setting <key> <value>
            // phys raycast ox oy oz dx dy dz <expectedEntity|none> | overlap ox oy oz r <count>
            if (a.size() < 2) { err = "phys backend|expect_backend|setting|raycast|overlap"; return false; }
            auto& settings = PhysicsSettings::Get();
            if (a[1] == "backend" && a.size() > 2)
            {
                settings.Backend = a[2] == "mujoco" ? PhysicsBackend3D::MuJoCo : PhysicsBackend3D::Jolt;
                return true;
            }
            if (a[1] == "setting" && a.size() > 3)
            {
                float v = std::stof(a[3]);
                if (a[2] == "FixedTimestep") settings.FixedTimestep = v;
                else if (a[2] == "Interpolation") settings.Interpolation = v != 0.0f;
                else if (a[2] == "GravityY") settings.Gravity.y = v;
                else { err = "unknown setting"; return false; }
                return true;
            }
            auto* world = m_ActiveScene ? m_ActiveScene->GetPhysicsWorld3D() : nullptr;
            if (a[1] == "expect_backend" && a.size() > 2)
            {
                std::string name = world ? world->GetBackendName() : "None";
                Automation::Report("PHYS BACKEND " + name + " bodies=" + std::to_string(world ? world->GetBodyCount() : 0));
                if (name != a[2]) { err = "backend is " + name; return false; }
                return true;
            }
            if (a[1] == "raycast2d" && a.size() > 6)
            {
                auto* w2 = m_ActiveScene->GetPhysicsWorld2D();
                RaycastHit2D hit;
                bool any = w2 && w2->Raycast({ std::stof(a[2]), std::stof(a[3]) }, { std::stof(a[4]), std::stof(a[5]) }, 1000.0f, hit);
                std::string name = any && m_ActiveScene->m_Registry.valid((entt::entity)hit.Entity)
                    ? Entity{ (entt::entity)hit.Entity, m_ActiveScene.get() }.GetComponent<TagComponent>().Tag : std::string("none");
                Automation::Report("RAYCAST2D hit=" + name + " dist=" + std::to_string(hit.Distance));
                if (name != a[6]) { err = "hit " + name; return false; }
                return true;
            }
            if (!world) { err = "no physics world"; return false; }
            if (a[1] == "raycast" && a.size() > 8)
            {
                Physics3D::RaycastHit hit;
                bool any = world->Raycast({ std::stof(a[2]), std::stof(a[3]), std::stof(a[4]) }, { std::stof(a[5]), std::stof(a[6]), std::stof(a[7]) }, 1000.0f, hit);
                std::string name = "none";
                if (any)
                {
                    Entity h{ (entt::entity)hit.Entity, m_ActiveScene.get() };
                    name = m_ActiveScene->m_Registry.valid((entt::entity)hit.Entity) ? h.GetComponent<TagComponent>().Tag : "?";
                }
                Automation::Report("RAYCAST hit=" + name + " dist=" + std::to_string(hit.Distance) + " normal=" + std::to_string(hit.Normal.x) + "," +
                                   std::to_string(hit.Normal.y) + "," + std::to_string(hit.Normal.z));
                if (name != a[8]) { err = "hit " + name; return false; }
                return true;
            }
            if (a[1] == "overlap" && a.size() > 6)
            {
                std::vector<uint32_t> ids;
                world->OverlapSphere({ std::stof(a[2]), std::stof(a[3]), std::stof(a[4]) }, std::stof(a[5]), ids);
                std::string names;
                for (uint32_t id : ids)
                    names += " " + (m_ActiveScene->m_Registry.valid((entt::entity)id) ? Entity{ (entt::entity)id, m_ActiveScene.get() }.GetComponent<TagComponent>().Tag : std::string("?"));
                Automation::Report("OVERLAP " + std::to_string(ids.size()) + names);
                if ((int)ids.size() != std::atoi(a[6].c_str())) { err = "overlap " + std::to_string(ids.size()); return false; }
                return true;
            }
            err = "unknown phys command";
            return false;
        });
        Automation::RegisterCommand("pose", [this](const Args& a, std::string& err) {
            // pose mark <name> | pose expect_same <name>: the world transform is the same as at the mark, to the last bit
            if (a.size() < 3 || !m_ActiveScene) { err = "pose mark|expect_same <name>"; return false; }
            Entity found{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!found && tag.Tag == a[2]) found = Entity{ id, m_ActiveScene.get() }; });
            if (!found) { err = "entity not found"; return false; }
            static std::unordered_map<std::string, glm::mat4> s_Marks;
            const glm::mat4 now = found.GetComponent<TransformComponent>().WorldTransform;
            if (a[1] == "mark") { s_Marks[a[2]] = now; return true; }
            const auto mark = s_Marks.find(a[2]);
            if (mark == s_Marks.end()) { err = "no mark"; return false; }
            for (int column = 0; column < 4; ++column)
                for (int row = 0; row < 4; ++row)
                    if (now[column][row] != mark->second[column][row])
                    {
                        std::ostringstream text;
                        text << std::setprecision(10) << a[2] << ": column " << column << " row " << row << " was " << mark->second[column][row] << ", is " << now[column][row];
                        err = text.str();
                        return false;
                    }
            return true;
        });
        Automation::RegisterCommand("expect_position", [this](const Args& a, std::string& err) {
            // expect_position <name> <x|y|z> <above|below> <value>  (the active scene in play mode)
            if (a.size() < 5 || !m_ActiveScene) { err = "expect_position <name> <axis> <above|below> <value>"; return false; }
            Entity found{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!found && tag.Tag == a[1]) found = Entity{ id, m_ActiveScene.get() }; });
            if (!found) { err = "entity not found"; return false; }
            glm::vec3 p = glm::vec3(found.GetComponent<TransformComponent>().WorldTransform[3]);
            int axis = a[2] == "x" ? 0 : a[2] == "y" ? 1 : 2;
            float want = std::stof(a[4]);
            Automation::Report("POSITION " + a[1] + " " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z));
            bool ok = a[3] == "above" ? p[axis] > want : p[axis] < want;
            if (!ok) { err = a[1] + "." + a[2] + "=" + std::to_string(p[axis]) + " not " + a[3] + " " + a[4]; return false; }
            return true;
        });
        Automation::RegisterCommand("particles", [this](const Args& a, std::string& err) {
            // particles create <preset> <name> [x y z] | expect_count <name> <above|below> <n>
            if (a.size() < 3 || !m_ActiveScene) { err = "particles create <preset> <name> | expect_count <name> <above|below> <n>"; return false; }
            if (a[1] == "create")
            {
                Entity e = m_ActiveScene->CreateEntity(a.size() > 3 ? a[3] : a[2]);
                auto& ps = e.AddComponent<ParticleSystemComponent>();
                if (!ParticleSystem::ApplyPreset(ps, a[2])) { err = "unknown preset"; return false; }
                if (a.size() > 6) e.GetComponent<TransformComponent>().Position = { std::stof(a[4]), std::stof(a[5]), std::stof(a[6]) };
                SelectEntityEverywhere(e);
                return true;
            }
            if (a[1] == "expect_count" && a.size() > 4)
            {
                Entity found{};
                m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!found && tag.Tag == a[2]) found = Entity{ id, m_ActiveScene.get() }; });
                if (!found || !found.HasComponent<ParticleSystemComponent>()) { err = "no particle system " + a[2]; return false; }
                size_t n = found.GetComponent<ParticleSystemComponent>().RT->Particles.size();
                Automation::Report("PARTICLES " + a[2] + " " + std::to_string(n));
                int want = std::atoi(a[4].c_str());
                bool ok = a[3] == "above" ? (int)n > want : (int)n < want;
                if (!ok) { err = "count " + std::to_string(n); return false; }
                return true;
            }
            err = "unknown particles command";
            return false;
        });
        Automation::RegisterCommand("script", [this](const Args& a, std::string& err) {
            // script add <entity> <path>                 add a script component (class: the first script in the file)
            // script set <entity> <field> <int|float|bool|string> <value>   an Inspector field value (the live value in play mode too)
            // script expect <entity> <field> <value>     the live field value in play mode (a text comparison)
            // script expect_pos <entity> <axis x|y|z> <above|below> <value>
            // "Entity@Class" instead of <entity>: pick the named one among several scripts on the same entity
            // script new <language id> <path>              write the "New Script" template (the same as the Content Browser)
            if (a.size() > 3 && a[1] == "new")
            {
                auto* runtime = Scripting::ScriptRuntimes::ForLanguage(a[2]);
                if (!runtime) { err = "no script language '" + a[2] + "'"; return false; }
                std::filesystem::path path = a[3];
                if (path.is_relative() && Project::GetActive()) path = Project::GetActiveProjectDirectory() / path;
                std::error_code ec;
                std::filesystem::create_directories(path.parent_path(), ec);
                std::ofstream(path, std::ios::binary) << runtime->GetNewScriptTemplate(path.stem().string());
                return std::filesystem::exists(path, ec);
            }
            if (a.size() < 3 || !m_ActiveScene) { err = "script new|add|set|expect|expect_pos ..."; return false; }
            std::string entityName = a[2], className;
            if (auto at = entityName.rfind('@'); at != std::string::npos && at > 0)
            {
                className = entityName.substr(at + 1);
                entityName = entityName.substr(0, at);
            }
            Entity e{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!e && tag.Tag == entityName) e = Entity{ id, m_ActiveScene.get() }; });
            if (!e) { err = "no entity " + entityName; return false; }
            if (a[1] == "add" && a.size() > 3)
            {
                // The same rule as dropping into the Inspector: a Data Asset class is not added to an object (a
                // warning window opens)
                if (AssetActions::RefuseDataScript(a[3])) { err = "'" + a[3] + "' defines only Data Asset classes"; return false; }
                auto& sc = e.HasComponent<ConquerorScriptComponent>() ? e.GetComponent<ConquerorScriptComponent>() : e.AddComponent<ConquerorScriptComponent>();
                ConquerorScriptData data;
                data.ScriptPath = a[3];
                // A project-relative path: resolve it to an absolute path for the class info
                std::string probe = a[3];
                if (std::filesystem::path(probe).is_relative() && Project::GetActive())
                {
                    auto candidate = Project::GetActiveProjectDirectory() / probe;
                    if (std::filesystem::exists(candidate)) probe = candidate.string();
                }
                std::vector<std::string> classes;
                if (auto* rt = Scripting::ScriptRuntimes::ForPath(probe))
                    rt->GetClasses(probe, classes, nullptr);
                if (!classes.empty()) data.ClassName = classes.front();
                sc.Scripts.push_back(data);
                SelectEntityEverywhere(e);
                return true;
            }
            if (!e.HasComponent<ConquerorScriptComponent>() || e.GetComponent<ConquerorScriptComponent>().Scripts.empty()) { err = "no script on " + a[2]; return false; }
            auto& scripts = e.GetComponent<ConquerorScriptComponent>().Scripts;
            // The class name or (if the class name was not saved) the file name
            auto found = std::find_if(scripts.begin(), scripts.end(), [&](const auto& s) {
                return className.empty() || s.ClassName == className || std::filesystem::path(s.ScriptPath).stem().string() == className;
            });
            if (found == scripts.end()) { err = "no script class " + className + " on " + entityName; return false; }
            auto& script = *found;
            if (a[1] == "set" && a.size() > 5)
            {
                ScriptFieldOverride v;
                if (a[4] == "int") { v.Type = ScriptFieldOverride::Kind::Int; v.Int = std::atoll(a[5].c_str()); }
                else if (a[4] == "float") { v.Type = ScriptFieldOverride::Kind::Float; v.Float = std::atof(a[5].c_str()); }
                else if (a[4] == "bool") { v.Type = ScriptFieldOverride::Kind::Bool; v.Bool = a[5] == "true"; }
                else { v.Type = ScriptFieldOverride::Kind::String; v.String = a[5]; }
                script.FieldOverrides[a[3]] = v;
                // If the script runs in play mode the live value changes too (not only the initial
                // value)
                if (script.Instance && script.Runtime)
                {
                    Scripting::ScriptValue sv;
                    if (a[4] == "int") sv = Scripting::ScriptValue::MakeInt(std::atoll(a[5].c_str()));
                    else if (a[4] == "float") sv = Scripting::ScriptValue::MakeFloat(std::atof(a[5].c_str()));
                    else if (a[4] == "bool") sv = Scripting::ScriptValue::MakeBool(a[5] == "true");
                    else sv = Scripting::ScriptValue::MakeString(a[5]);
                    if (!static_cast<Scripting::ScriptRuntime*>(script.Runtime)->SetField(script.Instance, a[3], sv)) { err = "no live field " + a[3]; return false; }
                }
                return true;
            }
            if (a[1] == "expect" && a.size() > 4)
            {
                Scripting::ScriptValue sv;
                std::string got;
                auto* rt = static_cast<Scripting::ScriptRuntime*>(script.Runtime);
                if (!script.Instance || !rt || !rt->GetField(script.Instance, a[3], sv, &got)) { err = "script not running or no field " + a[3]; return false; }
                CQS::Value v = Scripting::ScriptRuntimes::ToValue(sv);
                Automation::Report("SCRIPT " + a[2] + "." + a[3] + " = " + got);
                if (!a[4].empty() && (a[4][0] == '>' || a[4][0] == '<'))
                {
                    double want = std::atof(a[4].c_str() + 1);
                    bool ok = a[4][0] == '>' ? v.ToNumber() > want : v.ToNumber() < want;
                    if (!ok) { err = "got " + got; return false; }
                    return true;
                }
                if (got != a[4]) { err = "got " + got; return false; }
                return true;
            }
            if (a[1] == "call" && a.size() > 3)
            {
                // script call <entity> <method> [args...]: numeric arguments as numbers, the others
                // as text
                auto* rt = static_cast<Scripting::ScriptRuntime*>(script.Runtime);
                if (!script.Instance || !rt) { err = "script not running"; return false; }
                std::vector<CQS::Value> args;
                for (size_t i = 4; i < a.size(); ++i)
                {
                    char* end = nullptr;
                    double num = std::strtod(a[i].c_str(), &end);
                    if (end && *end == '\0' && !a[i].empty())
                        args.push_back(a[i].find('.') == std::string::npos ? CQS::Value::MakeInt((int64_t)num) : CQS::Value::MakeFloat(num));
                    else
                        args.push_back(CQS::Value::MakeString(a[i]));
                }
                if (!rt->Invoke(script.Instance, a[3], args.empty() ? nullptr : args.data(), (int)args.size()))
                {
                    err = "call failed: " + a[3];
                    return false;
                }
                return true;
            }
            if (a[1] == "expect_pos" && a.size() > 5)
            {
                glm::vec3 p = e.GetComponent<TransformComponent>().Position;
                float val = a[3] == "x" ? p.x : (a[3] == "y" ? p.y : p.z);
                Automation::Report("POS " + a[2] + "." + a[3] + " = " + std::to_string(val));
                float want = std::stof(a[5]);
                bool ok = a[4] == "above" ? val > want : val < want;
                if (!ok) { err = "value " + std::to_string(val); return false; }
                return true;
            }
            err = "unknown script command";
            return false;
        });
        Automation::RegisterCommand("cvar", [](const Args& a, std::string& err) {
            // cvar <console line...> | cvar expect <name> <value | >N | <N>
            if (a.size() < 2) { err = "cvar <line> | cvar expect <name> <value>"; return false; }
            if (a[1] == "expect" && a.size() > 3)
            {
                ConsoleVariable* v = ConsoleSystem::FindVariable(a[2]);
                if (!v || !v->Get) { err = "no cvar " + a[2]; return false; }
                std::string got = v->Get();
                Automation::Report("CVAR " + a[2] + " = " + got);
                if (!a[3].empty() && (a[3][0] == '>' || a[3][0] == '<'))
                {
                    double have = std::atof(got.c_str()), want = std::atof(a[3].c_str() + 1);
                    if (a[3][0] == '>' ? have > want : have < want) return true;
                    err = "got " + got;
                    return false;
                }
                if (got != a[3]) { err = "got " + got; return false; }
                return true;
            }
            std::string line;
            for (size_t i = 1; i < a.size(); ++i) line += (i > 1 ? " " : "") + a[i];
            std::string output;
            bool ok = ConsoleSystem::Execute(line, output);
            Automation::Report("CVAR> " + output);
            if (!ok) err = output;
            return ok;
        });
        Automation::RegisterCommand("script_errors", [](const Args& a, std::string& err) {
            // script_errors mark | expect <n>: the number of ConquerorScript errors reported since the
            // mark
            static uint64_t s_Mark = 0;
            if (a.size() >= 2 && a[1] == "mark") { s_Mark = CQS::CQSEngine::GetErrorCount(); return true; }
            if (a.size() >= 3 && a[1] == "expect")
            {
                uint64_t got = CQS::CQSEngine::GetErrorCount() - s_Mark;
                Automation::Report("SCRIPT_ERRORS " + std::to_string(got));
                if (got != (uint64_t)std::atoll(a[2].c_str()))
                {
                    err = "got " + std::to_string(got) + " (last: " + CQS::CQSEngine::GetLastError() + ")";
                    return false;
                }
                return true;
            }
            err = "script_errors mark | expect <n>";
            return false;
        });
        Automation::RegisterCommand("code", [this](const Args& a, std::string& err) {
            // code open <path> | type <text> | expect_completion <label> | accept [i] | expect_text <substring>
            // code expect_problems <n> | save
            if (a.size() < 2 || !m_CodeEditorPanel) { err = "code open|type|expect_completion|accept|expect_text|expect_problems|save"; return false; }
            auto unescape = [](std::string t) {
                std::string out;
                for (size_t i = 0; i < t.size(); ++i)
                {
                    if (t[i] == '\\' && i + 1 < t.size())
                    {
                        char c = t[++i];
                        out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 's' ? ' ' : c;
                    }
                    else out += t[i];
                }
                return out;
            };
            auto join = [&](size_t from) { std::string r; for (size_t i = from; i < a.size(); ++i) r += (i > from ? " " : "") + a[i]; return r; };
            if (a[1] == "open" && a.size() > 2) { m_CodeEditorPanel->OpenFile(a[2]); return true; }
            if (a[1] == "type") return m_CodeEditorPanel->TypeText(unescape(join(2)));
            if (a[1] == "accept") return m_CodeEditorPanel->AcceptCompletion(a.size() > 2 ? std::atoi(a[2].c_str()) : -1);
            if (a[1] == "save") { m_CodeEditorPanel->SaveFile(); return true; }
            if (a[1] == "replace" && a.size() > 3)
            {
                int n = m_CodeEditorPanel->ReplaceAllText(unescape(a[2]), unescape(a[3]));
                Automation::Report("REPLACED " + std::to_string(n));
                if (n == 0) { err = "nothing replaced"; return false; }
                return true;
            }
            if (a[1] == "expect_completion" && a.size() > 2)
            {
                auto labels = m_CodeEditorPanel->GetCompletionLabels();
                std::string shown;
                for (size_t i = 0; i < labels.size() && i < 8; ++i) shown += (i ? ", " : "") + labels[i];
                Automation::Report("COMPLETIONS [" + shown + "]");
                if (std::find(labels.begin(), labels.end(), a[2]) == labels.end()) { err = "'" + a[2] + "' not in completions"; return false; }
                return true;
            }
            if (a[1] == "expect_text" && a.size() > 2)
            {
                std::string want = unescape(join(2));
                if (m_CodeEditorPanel->GetActiveText().find(want) == std::string::npos) { err = "text does not contain: " + want; return false; }
                return true;
            }
            if (a[1] == "expect_problems" && a.size() > 2)
            {
                int n = m_CodeEditorPanel->GetDiagnosticCount();
                Automation::Report("PROBLEMS " + std::to_string(n));
                if (n != std::atoi(a[2].c_str())) { err = "problems " + std::to_string(n); return false; }
                return true;
            }
            err = "unknown code command";
            return false;
        });
        Automation::RegisterCommand("vs", [this](const Args& a, std::string& err) {
            // vs new <path> | open <path> | node <alias> <type> [x y] | link <a> <pin> <b> <pin> | macro <name> | edit <macro|graph>
            // vs default <alias> <pin> <value> | prop <alias> <key> <value> | var <name> <type> <default> [private]
            // vs save | expect_errors <n> | expect_code <substring> | remove <alias> | undo | redo
            static std::map<std::string, int> s_Alias;
            if (a.size() < 2 || !m_VisualScriptPanel) { err = "vs new|open|node|link|default|prop|var|save|expect_errors|expect_code"; return false; }
            auto unescape = [](std::string t) {
                std::string out;
                for (size_t i = 0; i < t.size(); ++i)
                {
                    if (t[i] == '\\' && i + 1 < t.size())
                    {
                        char c = t[++i];
                        out += c == 'n' ? '\n' : c == 's' ? ' ' : c;
                    }
                    else out += t[i];
                }
                return out;
            };
            auto& panel = *m_VisualScriptPanel;
            // The node commands in the edited graph (the event graph or the open macro); the variables in
            // the parent graph
            auto& top = panel.GetGraph();
            auto& graph = panel.GetEditedGraph();
            auto node = [&](const std::string& alias) {
                auto it = s_Alias.find(alias);
                return it != s_Alias.end() ? it->second : std::atoi(alias.c_str());
            };
            if ((a[1] == "new" || a[1] == "open") && a.size() > 2)
            {
                std::filesystem::path path = a[2];
                if (path.is_relative() && Project::GetActive()) path = Project::GetActiveProjectDirectory() / path;
                if (a[1] == "new")
                {
                    Visual::Graph g;
                    g.Name = path.stem().string();
                    if (!g.Save(path.string())) { err = "cannot write " + path.string(); return false; }
                }
                s_Alias.clear();
                panel.Open(path);
                panel.GetIsOpen() = true;
                if (panel.GetPath() != path) { err = "cannot open " + path.string(); return false; }
                return true;
            }
            // vs macro <name>: creates and opens a new Blueprint Macro (tunnels: <name>.in, <name>.out); vs edit <macro|graph>: the edited
            // graph
            if (a[1] == "macro" && a.size() > 2)
            {
                if (top.FindMacro(a[2])) { err = "macro exists " + a[2]; return false; }
                auto& m = top.AddMacro(a[2]);
                for (auto& n : m.Body->Nodes)
                    s_Alias[a[2] + (n.Type == "macro.inputs" ? ".in" : ".out")] = n.Id;
                panel.OpenMacro(a[2]);
                panel.MarkEdited();
                return true;
            }
            if (a[1] == "edit" && a.size() > 2)
            {
                panel.OpenMacro(a[2] == "graph" ? std::string() : a[2]);
                return true;
            }
            if (a[1] == "node" && a.size() > 3)
            {
                float x = a.size() > 5 ? std::stof(a[4]) : 40.0f + 240.0f * (float)(graph.Nodes.size() % 4);
                float y = a.size() > 5 ? std::stof(a[5]) : 40.0f + 160.0f * (float)(graph.Nodes.size() / 4);
                int id = graph.AddNode(a[3], x, y);
                if (!id) { err = "unknown node type " + a[3]; return false; }
                s_Alias[a[2]] = id;
                panel.MarkEdited();
                return true;
            }
            if (a[1] == "link" && a.size() > 5)
            {
                if (!graph.Connect(node(a[2]), a[3], node(a[4]), a[5], &err)) return false;
                panel.MarkEdited();
                return true;
            }
            if ((a[1] == "default" || a[1] == "prop") && a.size() > 4)
            {
                Visual::Node* n = graph.FindNode(node(a[2]));
                if (!n) { err = "no node " + a[2]; return false; }
                (a[1] == "default" ? n->InputDefaults : n->Properties)[a[3]] = unescape(a[4]);
                panel.MarkEdited();
                return true;
            }
            if (a[1] == "var" && a.size() > 4)
            {
                Visual::Variable v;
                v.Name = a[2];
                v.Type = Visual::PinTypeFromName(a[3]);
                v.Default = unescape(a[4]);
                v.Public = !(a.size() > 5 && a[5] == "private");
                if (Visual::Variable* existing = top.FindVariable(v.Name)) *existing = v;
                else top.Variables.push_back(v);
                panel.MarkEdited();
                return true;
            }
            if (a[1] == "remove" && a.size() > 2) { graph.RemoveNode(node(a[2])); panel.MarkEdited(); return true; }
            if ((a[1] == "expect_nodes" || a[1] == "expect_links") && a.size() > 2)
            {
                bool nodes = a[1] == "expect_nodes";
                int n = (int)(nodes ? graph.Nodes.size() : graph.Links.size());
                Automation::Report(std::string("VS ") + (nodes ? "NODES " : "LINKS ") + std::to_string(n));
                if (n != std::atoi(a[2].c_str())) { err = "count " + std::to_string(n); return false; }
                return true;
            }
            if (a[1] == "save") { if (!panel.Save()) { err = "save failed"; return false; } return true; }
            // vs breakpoint <alias> on|off | expect_hits <alias> <n|>n> | expect_paused true|false
            if (a[1] == "breakpoint" && a.size() > 3)
            {
                Visual::Debugger::SetBreakpoint(panel.DebugKey(), node(a[2]), a[3] == "on");
                return true;
            }
            if (a[1] == "expect_hits" && a.size() > 3)
            {
                const uint64_t n = Visual::Debugger::HitCount(panel.DebugKey(), node(a[2]));
                Automation::Report("VS HITS " + a[2] + " = " + std::to_string(n));
                const bool ok = a[3][0] == '>' ? n > (uint64_t)std::stoll(a[3].substr(1)) : n == (uint64_t)std::stoll(a[3]);
                if (!ok) { err = "hits " + std::to_string(n); return false; }
                return true;
            }
            if (a[1] == "expect_paused" && a.size() > 2)
            {
                const bool paused = EditorState::Get().IsPaused();
                Automation::Report(std::string("VS PAUSED ") + (paused ? "true" : "false"));
                if (paused != (a[2] == "true")) { err = paused ? "paused" : "not paused"; return false; }
                return true;
            }
            if (a[1] == "expect_errors" && a.size() > 2)
            {
                std::string code = panel.GetGeneratedCode();
                int n = panel.GetErrorCount();
                Automation::Report("VS ERRORS " + std::to_string(n));
                if (n != std::atoi(a[2].c_str())) { err = "errors " + std::to_string(n) + "\n" + code; return false; }
                return true;
            }
            if (a[1] == "expect_code" && a.size() > 2)
            {
                std::string want;
                for (size_t i = 2; i < a.size(); ++i) want += (i > 2 ? " " : "") + a[i];
                want = unescape(want);
                std::string code = panel.GetGeneratedCode();
                if (code.find(want) == std::string::npos) { err = "generated code does not contain: " + want + "\n" + code; return false; }
                return true;
            }
            err = "unknown vs command";
            return false;
        });
        Automation::RegisterCommand("cqs", [](const Args& a, std::string& err) {
            // cqs <code...>   evaluate in the active script VM, report the result
            std::string code;
            for (size_t i = 1; i < a.size(); ++i) code += (i > 1 ? " " : "") + a[i];
            std::string out;
            bool ok = CQS::CQSEngine::Evaluate(code, out);
            Automation::Report("CQS " + code + " => " + out);
            if (!ok) err = out;
            return ok;
        });
        Automation::RegisterCommand("run_cqs_file", [this](const Args& a, std::string& err) {
            // run_cqs_file <path>: run a CQS file in the editor scene (outside the game), a path inside the project or a whole one: scene setup scripts
            if (a.size() < 2 || !m_ActiveScene) { err = "run_cqs_file <path>"; return false; }
            std::filesystem::path path(a[1]);
            if (path.is_relative() && !Project::GetActiveProjectDirectory().empty())
                if (std::error_code ec; std::filesystem::exists(Project::GetActiveProjectDirectory() / path, ec))
                    path = Project::GetActiveProjectDirectory() / path;
            std::ifstream f(path, std::ios::binary);
            if (!f) { err = "cannot read " + a[1]; return false; }
            std::string code((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            Scene* previous = ScriptContext::GetActiveScene();
            ScriptContext::SetActiveScene(m_ActiveScene.get());
            std::string out;
            bool ok = false;
            {
                ScriptContext::EntityScope scope(ScriptContext::NullEntity);
                ok = CQS::CQSEngine::Evaluate(code, out);
            }
            ScriptContext::SetActiveScene(previous);
            Automation::Report("RUN " + a[1] + (ok ? std::string(" ok") : " failed: " + out));
            if (!ok) err = out;
            return ok;
        });
        Automation::RegisterCommand("game_pixel_world", [this](const Args& a, std::string& err) {
            // game_pixel_world <x> <y> [z] [<r|g|b|a> <v | >v | <v> ...]: the colour (0..255) of a world point in the Game view from the
            // primary camera
            if (a.size() < 3 || !m_ActiveScene || !m_GamePanel || !m_GamePanel->GetFramebuffer()) { err = "game_pixel_world x y [channel cond]..."; return false; }
            Entity cam = m_ActiveScene->GetPrimaryCameraEntity();
            if (!cam) { err = "no primary camera"; return false; }
            const glm::mat4 vp = cam.GetComponent<CameraComponent>().Camera.GetProjection() * glm::inverse(cam.GetComponent<TransformComponent>().WorldTransform);
            size_t first = 3;
            float z = 0.0f;
            if (a.size() > 3 && (std::isdigit((unsigned char)a[3][0]) || a[3][0] == '-' || a[3][0] == '.'))
            {
                z = std::stof(a[3]);
                first = 4;
            }
            glm::vec4 clip = vp * glm::vec4(std::stof(a[1]), std::stof(a[2]), z, 1.0f);
            if (clip.w <= 0.0f) { err = "point behind camera"; return false; }
            auto fb = m_GamePanel->GetFramebuffer();
            const auto& spec = fb->GetSpecification();
            const int px = (int)((clip.x / clip.w * 0.5f + 0.5f) * (float)spec.Width), py = (int)((clip.y / clip.w * 0.5f + 0.5f) * (float)spec.Height);
            if (px < 0 || py < 0 || px >= (int)spec.Width || py >= (int)spec.Height) { err = "point outside the view"; return false; }
            uint8_t rgba[4] = {};
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, px, py, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sizeof(rgba), rgba);
            Automation::Report("PIXEL (" + a[1] + "," + a[2] + ") = " + std::to_string(rgba[0]) + " " + std::to_string(rgba[1]) + " " + std::to_string(rgba[2]) + " " + std::to_string(rgba[3]));
            for (size_t i = first; i + 1 < a.size(); i += 2)
            {
                const int ch = a[i] == "r" ? 0 : a[i] == "g" ? 1 : a[i] == "b" ? 2 : 3;
                const std::string& cond = a[i + 1];
                const int have = rgba[ch];
                bool ok;
                if (cond[0] == '>') ok = have > std::stoi(cond.substr(1));
                else if (cond[0] == '<') ok = have < std::stoi(cond.substr(1));
                else ok = std::abs(have - std::stoi(cond)) <= 6;
                if (!ok) { err = a[i] + " is " + std::to_string(have); return false; }
            }
            return true;
        });
        auto regionProbe = [](const std::shared_ptr<Framebuffer>& fb, const Args& a, std::string& err) -> bool {
            // game_region <u0> <v0> <u1> <v1> [<channel> <min|max|mean|detail> <v | >v | <v>]...: a region statistic in the Game view
            // (u, v 0..1, bottom-left corner 0,0). Channel: r g b a lum, red/green/blue = that channel's dominance over the others (r -
            // max(g, b)). detail: the mean horizontal neighbouring pixel difference (texture / cloud detail; ~0 on a flat colour
            // gradient); vdetail: the vertical neighbour difference (horizontal lines: the step edges of stairs, 315); edgeres: the
            // deviation of a horizontal / slanted edge crossing the region from a straight line (pixels, stair-stepping); speckle: the
            // percentage of pixels deviating from the 3x3 median by more than 8 levels (speckled noise)
            if (a.size() < 5 || !fb) { err = "region u0 v0 u1 v1 [channel stat cond]..."; return false; }
            const auto& spec = fb->GetSpecification();
            auto toPx = [](const std::string& v, uint32_t size) { return std::clamp((int)(std::stof(v) * (float)size), 0, (int)size - 1); };
            const int x0 = toPx(a[1], spec.Width), y0 = toPx(a[2], spec.Height), x1 = toPx(a[3], spec.Width), y1 = toPx(a[4], spec.Height);
            const int w = std::max(1, std::abs(x1 - x0) + 1), h = std::max(1, std::abs(y1 - y0) + 1);
            std::vector<uint8_t> px((size_t)w * h * 4);
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, std::min(x0, x1), std::min(y0, y1), 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                                 (GLsizei)px.size(), px.data());
            auto value = [&](size_t i, const std::string& ch) -> float {
                const float r = px[i * 4], g = px[i * 4 + 1], b = px[i * 4 + 2], al = px[i * 4 + 3];
                if (ch == "r") return r;
                if (ch == "g") return g;
                if (ch == "b") return b;
                if (ch == "a") return al;
                if (ch == "red") return r - std::max(g, b);
                if (ch == "green") return g - std::max(r, b);
                if (ch == "blue") return b - std::max(r, g);
                return 0.299f * r + 0.587f * g + 0.114f * b;
            };
            std::string report = "REGION " + std::to_string(w) + "x" + std::to_string(h);
            for (size_t k = 5; k + 2 < a.size(); k += 3)
            {
                const std::string& ch = a[k];
                const std::string& stat = a[k + 1];
                const std::string& cond = a[k + 2];
                float mn = 1e9f, mx = -1e9f, sum = 0.0f, diff = 0.0f, vdiff = 0.0f;
                const size_t n = (size_t)w * h;
                for (size_t i = 0; i < n; ++i)
                {
                    const float v = value(i, ch);
                    mn = std::min(mn, v);
                    mx = std::max(mx, v);
                    sum += v;
                    if ((int)(i % (size_t)w) + 1 < w)
                        diff += std::abs(value(i + 1, ch) - v);
                    if (i + (size_t)w < n)
                        vdiff += std::abs(value(i + (size_t)w, ch) - v);
                }
                float have = stat == "min" ? mn : stat == "max" ? mx : stat == "detail" ? diff / (float)std::max<size_t>(1, n - (size_t)h)
                           : stat == "vdetail" ? vdiff / (float)std::max<size_t>(1, n - (size_t)w) : sum / (float)n;
                if (stat == "speckle")
                {
                    // speckle: the share of inner pixels deviating from the 3x3 median by more than 8 levels (%, 340: SSAO's speckled
                    // noise). Thin lines (the grid) count too; they stay constant in an old / new comparison of the same image
                    size_t count = 0, total = 0;
                    for (int r = 1; r + 1 < h; ++r)
                        for (int c = 1; c + 1 < w; ++c)
                        {
                            float nb[9];
                            int k2 = 0;
                            for (int dy = -1; dy <= 1; ++dy)
                                for (int dx = -1; dx <= 1; ++dx)
                                    nb[k2++] = value((size_t)(r + dy) * w + (c + dx), ch);
                            std::nth_element(nb, nb + 4, nb + 9);
                            count += std::abs(value((size_t)r * w + c, ch) - nb[4]) > 8.0f ? 1 : 0;
                            ++total;
                        }
                    have = total ? 100.0f * (float)count / (float)total : 0.0f;
                }
                if (stat == "edgeres")
                {
                    // edgeres: the mean deviation of a horizontal / slanted edge crossing the region from a straight line (pixels, root mean
                    // square; 330): in every column the subpixel place of the largest vertical brightness difference is fitted to a line
                    // (those more than 2 pixels away are dropped and it is refitted). The better the anti-aliasing the straighter the edge:
                    // stair steps increase the deviation
                    std::vector<std::pair<double, double>> pts;
                    for (int c = 0; c < w; ++c)
                    {
                        int best = -1;
                        float bestG = 0.0f;
                        for (int r = 0; r + 1 < h; ++r)
                        {
                            const float g = std::abs(value((size_t)(r + 1) * w + c, ch) - value((size_t)r * w + c, ch));
                            if (g > bestG) { bestG = g; best = r; }
                        }
                        if (best < 1 || best + 2 >= h || bestG < 4.0f)
                            continue;
                        const float gm = std::abs(value((size_t)best * w + c, ch) - value((size_t)(best - 1) * w + c, ch));
                        const float gp = std::abs(value((size_t)(best + 2) * w + c, ch) - value((size_t)(best + 1) * w + c, ch));
                        const float den = gm - 2.0f * bestG + gp;
                        const double off = std::abs(den) > 1e-6f ? 0.5 * (gm - gp) / den : 0.0;
                        pts.push_back({ (double)c, best + 0.5 + std::clamp(off, -0.5, 0.5) });
                    }
                    auto fit = [](const std::vector<std::pair<double, double>>& p, double& k, double& b) {
                        double sx = 0, sy = 0, sxx = 0, sxy = 0;
                        for (const auto& [x, y] : p) { sx += x; sy += y; sxx += x * x; sxy += x * y; }
                        const double nn = (double)p.size(), d = nn * sxx - sx * sx;
                        k = std::abs(d) > 1e-9 ? (nn * sxy - sx * sy) / d : 0.0;
                        b = (sy - k * sx) / std::max(nn, 1.0);
                    };
                    have = 1e9f;
                    if (pts.size() >= 8)
                    {
                        double slope = 0, offset = 0;
                        fit(pts, slope, offset);
                        std::vector<std::pair<double, double>> in;
                        for (const auto& pt : pts)
                            if (std::abs(pt.second - (slope * pt.first + offset)) < 2.0)
                                in.push_back(pt);
                        if (in.size() >= 8)
                        {
                            fit(in, slope, offset);
                            double e = 0;
                            for (const auto& [x, y] : in) e += (y - (slope * x + offset)) * (y - (slope * x + offset));
                            have = (float)std::sqrt(e / (double)in.size());
                        }
                    }
                }
                if (stat == "detail" || stat == "vdetail" || stat == "edgeres" || stat == "speckle")
                {
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), "%.3f", have);
                    report += " " + ch + "." + stat + "=" + buf;
                }
                else
                    report += " " + ch + "." + stat + "=" + std::to_string((int)std::lround(have));
                bool ok;
                if (cond[0] == '>') ok = have > std::stof(cond.substr(1));
                else if (cond[0] == '<') ok = have < std::stof(cond.substr(1));
                else ok = std::abs(have - std::stof(cond)) <= 6.0f;
                if (!ok)
                {
                    Automation::Report(report);
                    err = ch + "." + stat + " is " + std::to_string(have);
                    return false;
                }
            }
            Automation::Report(report);
            return true;
        };
        // raytraced_effects <reflections|ao> <cond>: the number of pixels the ray-traced reflections / AO traced in the last frame (316;
        // ">0" means it runs)
        Automation::RegisterCommand("raytraced_effects", [](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "raytraced_effects <reflections|ao> <N|>N|<N> | raytraced_effects backend <hardware|software|any>"; return false; }
            if (a[1] == "backend")
            {
                // 316: the path that traces the rays (the hardware ray query or the compute BVH)
                const char* hw = RayTracingScene::GetHardwareBackend();
                Automation::Report(std::string("RAYTRACED backend = ") + (hw ? hw : "software BVH"));
                if (a[2] == "any")
                    return true;   // report only (a CI machine with unknown hardware: the image checks are the same on both paths)
                if ((a[2] == "hardware") != (hw != nullptr)) { err = std::string("backend is ") + (hw ? hw : "software BVH"); return false; }
                return true;
            }
            uint32_t refl = 0, ao = 0;
            RayTracedEffects::GetLastCounts(refl, ao);
            const int n = (int)(a[1] == "ao" ? ao : refl);
            Automation::Report("RAYTRACED " + a[1] + " pixels = " + std::to_string(n));
            const std::string& c = a[2];
            const int v = std::atoi(c.c_str() + ((c[0] == '>' || c[0] == '<') ? 1 : 0));
            const bool ok = c[0] == '>' ? n > v : c[0] == '<' ? n < v : n == v;
            if (!ok) { err = a[1] + " pixels " + std::to_string(n); return false; }
            return true;
        });
        Automation::RegisterCommand("game_region", [this, regionProbe](const Args& a, std::string& err) {
            return regionProbe(m_GamePanel ? m_GamePanel->GetFramebuffer() : nullptr, a, err);
        });
        // ar_camera_image <picture> [<from> <to> <step>] | off: the AR camera picture of a phone, sliding (picture pixels, step per frame)
        Automation::RegisterCommand("ar_camera_image", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "ar_camera_image <picture> [<from> <to> <step>] | off"; return false; }
            const auto value = [&a](size_t i) { return a.size() > i ? std::stof(a[i]) : 0.0f; };
            ARCore::SetTestPicture(a[1] == "off" ? "" : a[1], value(2), value(3), value(4));
            return true;
        });
        // ar_device: a phone in an AR session without a phone. What the device would report is written here, the scripts, the floor recognition and
        // the anchors run as on a phone.  on | off | state <state> [<failure>] | camera <x> <y> <z> [<pitch> <yaw>] [<fov>]
        // | plane <id> <up | down> <y> <x0> <z0> <x1> <z1> | remove <id> | points <y> <x0> <z0> <x1> <z1> <count> | light <intensity> [<r> <g> <b>]
        // | correct <x> <y> <z> (the device corrects its position: the anchors move by it) | frame <file> (one picture of a recorded room: a line
        // "camera <x> <y> <z> <qx> <qy> <qz> <qw> <fov>" a line "point <number> <x> <y> <z> <confidence>" for every feature
        // point and a line "picture <file>": what the camera sees) | picture <file> | wall <id> <x0> <z0> <x1> <z1> <y0> <y1>
        Automation::RegisterCommand("ar_device", [](const Args& a, std::string& err) {
            const auto value = [&a](size_t i, float otherwise) { return a.size() > i ? std::stof(a[i]) : otherwise; };
            const std::string what = a.size() > 1 ? a[1] : "";
            if (what == "off")
            {
                ARCore::EndTest();
                return true;
            }
            ARCore::TestDevice* device = ARCore::Test(what == "on");
            if (what == "on")
                return true;
            if (!device) { err = "ar_device on first"; return false; }
            if (what == "state" && a.size() > 2)
            {
                device->State = a[2];
                device->Failure = a.size() > 3 ? a[3] : "";
            }
            else if (what == "camera" && a.size() > 4)
            {
                device->CameraPosition = { value(2, 0.0f), value(3, 0.0f), value(4, 0.0f) };
                device->CameraRotation = glm::angleAxis(glm::radians(value(6, 0.0f)), glm::vec3(0.0f, 1.0f, 0.0f))
                                       * glm::angleAxis(glm::radians(value(5, 0.0f)), glm::vec3(1.0f, 0.0f, 0.0f));
                device->FovY = value(7, device->FovY);
            }
            else if (what == "plane" && a.size() > 8)
            {
                ARCore::Plane plane;
                plane.Id = (uint64_t)std::stoull(a[2]);
                plane.Type = a[3] == "down" ? 1 : 0;
                const float x0 = value(5, 0.0f), z0 = value(6, 0.0f), x1 = value(7, 0.0f), z1 = value(8, 0.0f);
                plane.Position = { (x0 + x1) * 0.5f, value(4, 0.0f), (z0 + z1) * 0.5f };
                plane.ExtentX = std::abs(x1 - x0);
                plane.ExtentZ = std::abs(z1 - z0);
                const float hx = plane.ExtentX * 0.5f, hz = plane.ExtentZ * 0.5f;
                // Cut corners like the outlines of a device, not a plain rectangle
                const float c = std::min(hx, hz) * 0.25f;
                plane.Polygon = { { -hx + c, -hz }, { hx - c, -hz }, { hx, -hz + c }, { hx, hz - c }, { hx - c, hz }, { -hx + c, hz }, { -hx, hz - c }, { -hx, -hz + c } };
                std::erase_if(device->Planes, [&plane](const ARCore::Plane& p) { return p.Id == plane.Id; });
                device->Planes.push_back(plane);
            }
            else if (what == "remove" && a.size() > 2)
                std::erase_if(device->Planes, [&a](const ARCore::Plane& p) { return a[2] == "all" || std::to_string(p.Id) == a[2]; });
            else if (what == "points" && a.size() > 7)
            {
                const int count = std::max(std::atoi(a[7].c_str()), 1), side = std::max((int)std::ceil(std::sqrt((float)count)), 1);
                for (int i = 0; i < count; ++i)
                {
                    // A jittered grid; the heights within a centimetre as from a device
                    const float u = ((float)(i % side) + 0.5f) / (float)side, v = ((float)(i / side) + 0.5f) / (float)side;
                    device->Points.emplace_back(glm::mix(value(3, 0.0f), value(5, 0.0f), u), value(2, 0.0f) + 0.01f * std::sin((float)i * 12.9898f),
                                                glm::mix(value(4, 0.0f), value(6, 0.0f), v), 0.8f);
                }
            }
            else if (what == "light" && a.size() > 2)
                device->Light = { true, value(2, 1.0f), { value(3, 1.0f), value(4, 1.0f), value(5, 1.0f) } };
            else if (what == "frame" && a.size() > 2)
            {
                std::ifstream file(a[2]);
                if (!file) { err = "cannot read " + a[2]; return false; }
                device->Points.clear();
                device->PointIds.clear();
                std::string word;
                while (file >> word)
                {
                    if (word == "camera")
                    {
                        glm::vec3& p = device->CameraPosition;
                        glm::quat& q = device->CameraRotation;
                        file >> p.x >> p.y >> p.z >> q.x >> q.y >> q.z >> q.w >> device->FovY;
                    }
                    else if (word == "point")
                    {
                        int32_t id = 0;
                        glm::vec4 p(0.0f);
                        file >> id >> p.x >> p.y >> p.z >> p.w;
                        device->PointIds.push_back(id);
                        device->Points.push_back(p);
                    }
                    else if (word == "picture")
                        file >> std::quoted(device->Picture);
                }
            }
            else if (what == "picture" && a.size() > 2)
                device->Picture = a[2] == "none" ? "" : a[2];
            else if (what == "wall" && a.size() > 8)
            {
                ARCore::Plane plane;
                plane.Id = (uint64_t)std::stoull(a[2]);
                plane.Type = 2;
                const glm::vec3 from(value(3, 0.0f), value(7, 0.0f), value(4, 0.0f)), to(value(5, 0.0f), value(8, 0.0f), value(6, 0.0f)), along(to.x - from.x, 0.0f, to.z - from.z);
                const float hx = glm::length(along) * 0.5f, hz = std::abs(to.y - from.y) * 0.5f;
                plane.Position = (from + to) * 0.5f;
                const glm::vec3 x = glm::normalize(along), y = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), x);     // the wall's normal
                plane.Rotation = glm::quat_cast(glm::mat3(x, y, glm::cross(x, y)));
                plane.ExtentX = hx * 2.0f;
                plane.ExtentZ = hz * 2.0f;
                plane.Polygon = { { -hx, -hz }, { hx, -hz }, { hx, hz }, { -hx, hz } };
                std::erase_if(device->Planes, [&plane](const ARCore::Plane& p) { return p.Id == plane.Id; });
                device->Planes.push_back(plane);
            }
            else if (what == "correct" && a.size() > 4)
                device->Correction = { value(2, 0.0f), value(3, 0.0f), value(4, 0.0f) };
            else
            {
                err = "ar_device on | off | state | camera | plane | wall | remove | points | light | correct | frame | picture";
                return false;
            }
            return true;
        });
        // ar_floor_selftest: the floor search of the AR functions in a drawn room (XR/ARFloorTest.cpp)
        Automation::RegisterCommand("ar_floor_selftest", [](const Args&, std::string& err) {
            std::string report;
            const bool ok = ARCore::FloorSelfTest(report);
            CQ_CORE_INFO("ar_floor_selftest:\n{0}", report);
            if (!ok)
                err = report;
            return ok;
        });
        // viewport_region: the same statistic on the Viewport (scene view) image
        Automation::RegisterCommand("viewport_region", [this, regionProbe](const Args& a, std::string& err) {
            return regionProbe(m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr, a, err);
        });
        // game_region_compare <A: u0 v0 u1 v1> <B: u0 v0 u1 v1> <v | >v | <v>: the mean brightness difference |A - B| of two regions
        // in the Game view (0-255; u, v 0..1, bottom-left corner 0,0). An exposure-independent neighbouring region comparison (e.g. a
        // sharp border on the ground)
        Automation::RegisterCommand("game_region_compare", [this](const Args& a, std::string& err) {
            const std::shared_ptr<Framebuffer> fb = m_GamePanel ? m_GamePanel->GetFramebuffer() : nullptr;
            if (a.size() < 10 || !fb) { err = "game_region_compare u0 v0 u1 v1 u0 v0 u1 v1 <cond>"; return false; }
            const auto& spec = fb->GetSpecification();
            auto meanLum = [&](size_t k) {
                auto toPx = [](const std::string& v, uint32_t size) { return std::clamp((int)(std::stof(v) * (float)size), 0, (int)size - 1); };
                const int x0 = toPx(a[k], spec.Width), y0 = toPx(a[k + 1], spec.Height), x1 = toPx(a[k + 2], spec.Width), y1 = toPx(a[k + 3], spec.Height);
                const int w = std::max(1, std::abs(x1 - x0) + 1), h = std::max(1, std::abs(y1 - y0) + 1);
                std::vector<uint8_t> px((size_t)w * h * 4);
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, std::min(x0, x1), std::min(y0, y1), 0, w, h, 1, GL_RGBA,
                                     GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
                double sum = 0.0;
                for (size_t i = 0; i < (size_t)w * h; ++i)
                    sum += 0.299 * px[i * 4] + 0.587 * px[i * 4 + 1] + 0.114 * px[i * 4 + 2];
                return (float)(sum / ((double)w * h));
            };
            const float ma = meanLum(1), mb = meanLum(5), have = std::abs(ma - mb);
            Automation::Report("REGION COMPARE A=" + std::to_string(ma) + " B=" + std::to_string(mb) + " |A-B|=" + std::to_string(have));
            const std::string& cond = a[9];
            bool ok;
            if (cond[0] == '>') ok = have > std::stof(cond.substr(1));
            else if (cond[0] == '<') ok = have < std::stof(cond.substr(1));
            else ok = std::abs(have - std::stof(cond)) <= 6.0f;
            if (!ok) err = "|A-B| is " + std::to_string(have);
            return ok;
        });
        // game_region_change mark <u0 v0 u1 v1> | expect <u0 v0 u1 v1> <v | >v | <v>: the mean per-pixel change of the region in the Game view since the
        // marked moment (0-255, the RGB mean). A motion / sway / stillness check
        // game_flicker <frames> [u0 v0 u1 v1] [max% <percent>] [max8% <percent>] [save <png>]: while the camera is still, the brightness range (largest -
        // smallest, 0-255) of every pixel of the Game image over the next N frames: a measure of blinking / flicker (260). Report: the mean range, the
        // percentage of pixels whose range exceeds 8 and 16; if max% is given, FAIL when those above 16 exceed this percentage
        // viewport_flicker: the same in the editor Viewport (285: your framing was the Viewport, the gaps between the cubes with FSR AA + NIS while the
        // camera was still)
        auto flickerCommand = [](const std::string& name, std::function<std::shared_ptr<Framebuffer>()> image) {
            return [name, image](const Args& a, std::string& err) {
            if (a.size() < 2 || !image()) { err = name + " <frames> [u0 v0 u1 v1] [max% p]"; return false; }
            const int frames = std::max(2, std::atoi(a[1].c_str()));
            float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f, maxPercent = -1.0f, max8Percent = -1.0f;
            std::string heatmap;   // save <png>: the range heat map (for inspection)
            size_t k = 2;
            if (a.size() >= 6 && a[2] != "max%" && a[2] != "max8%" && a[2] != "save") { u0 = std::stof(a[2]); v0 = std::stof(a[3]); u1 = std::stof(a[4]); v1 = std::stof(a[5]); k = 6; }
            for (; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max%") maxPercent = std::stof(a[k + 1]);
                else if (a[k] == "max8%") max8Percent = std::stof(a[k + 1]);
                else if (a[k] == "save") heatmap = a[k + 1];
            }
            struct Acc { std::vector<uint8_t> Lo, Hi; int W = 0, H = 0, Seen = 0; };
            auto acc = std::make_shared<Acc>();
            Automation::AddFrameCheck(name == "viewport_flicker" ? "viewport flicker" : "game flicker", frames,
                                      [image, acc, frames, u0, v0, u1, v1, maxPercent, max8Percent, heatmap](uint32_t, uint32_t, std::string& e) {
                const std::shared_ptr<Framebuffer> fb = image();
                if (!fb) { e = "no image"; return false; }
                const auto& spec = fb->GetSpecification();
                const int x0 = (int)(u0 * spec.Width), y0 = (int)(v0 * spec.Height);
                const int w = std::max(1, (int)((u1 - u0) * spec.Width)), h = std::max(1, (int)((v1 - v0) * spec.Height));
                std::vector<uint8_t> px((size_t)w * h * 4);
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, x0, y0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
                if (acc->W != w || acc->H != h) { acc->W = w; acc->H = h; acc->Lo.assign((size_t)w * h, 255); acc->Hi.assign((size_t)w * h, 0); acc->Seen = 0; }
                for (size_t i = 0; i < (size_t)w * h; ++i)
                {
                    const uint8_t l = (uint8_t)((px[i * 4] * 54 + px[i * 4 + 1] * 183 + px[i * 4 + 2] * 19) >> 8);
                    acc->Lo[i] = std::min(acc->Lo[i], l);
                    acc->Hi[i] = std::max(acc->Hi[i], l);
                }
                if (++acc->Seen < frames)
                    return true;
                double sum = 0.0;
                size_t over8 = 0, over16 = 0;
                const size_t n = acc->Lo.size();
                for (size_t i = 0; i < n; ++i)
                {
                    const int r = acc->Hi[i] - acc->Lo[i];
                    sum += r;
                    over8 += r > 8;
                    over16 += r > 16;
                }
                const double p16 = 100.0 * (double)over16 / (double)std::max<size_t>(1, n);
                char line[200];
                std::snprintf(line, sizeof(line), "FLICKER %d frames: mean range %.3f, >8: %.3f%%, >16: %.3f%%", frames, sum / std::max<size_t>(1, n),
                              100.0 * (double)over8 / (double)std::max<size_t>(1, n), p16);
                Automation::Report(line);
                if (!heatmap.empty())
                {
                    // Grey: the image (the highest brightness), red: the range x4; the GL rows bottom
                    // to top
                    std::vector<uint8_t> img((size_t)acc->W * acc->H * 3);
                    for (int y = 0; y < acc->H; ++y)
                        for (int x = 0; x < acc->W; ++x)
                        {
                            const size_t s = (size_t)(acc->H - 1 - y) * acc->W + x, d = ((size_t)y * acc->W + x) * 3;
                            const int r = std::min(255, (acc->Hi[s] - acc->Lo[s]) * 4);
                            const int g = acc->Hi[s] / 3;
                            img[d] = (uint8_t)std::max(r, g);
                            img[d + 1] = (uint8_t)g;
                            img[d + 2] = (uint8_t)g;
                        }
                    stbi_write_png(heatmap.c_str(), acc->W, acc->H, 3, img.data(), acc->W * 3);
                }
                if (maxPercent >= 0.0f && p16 > maxPercent) { e = std::string("flicker over the limit: ") + line; return false; }
                const double p8 = 100.0 * (double)over8 / (double)std::max<size_t>(1, n);
                if (max8Percent >= 0.0f && p8 > max8Percent) { e = std::string("flicker over the limit: ") + line; return false; }
                return true;
            });
            return true;
            };
        };
        Automation::RegisterCommand("game_flicker", flickerCommand("game_flicker", [this]() { return m_GamePanel ? m_GamePanel->GetFramebuffer() : nullptr; }));
        Automation::RegisterCommand("viewport_flicker", flickerCommand("viewport_flicker", [this]() { return m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr; }));
        // viewport_grid_over_blue <frames> [max n] [diff d] (355): was the grid drawn over blue objects (the FPS template's pyramid). In every
        // frame, the pixels 3 pixels in from the edge that are blue in the same frame's image before the grid (the gap between the cubes and
        // the anti-aliased pixels of the edge are outside) are compared with the final image; a pixel differing by more than d levels (24) = a
        // grid trace on top of the cube. While the camera moved fast the flicker counter skipped the clipping and left pieces of grid lines on
        // top of the cubes
        Automation::RegisterCommand("viewport_grid_over_blue", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ViewportPanel) { err = "viewport_grid_over_blue <frames> [max n] [diff d]"; return false; }
            const int frames = std::max(1, std::atoi(a[1].c_str()));
            int maxLimit = -1, diffLimit = 24;
            for (size_t k = 2; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max") maxLimit = std::atoi(a[k + 1].c_str());
                else if (a[k] == "diff") diffLimit = std::max(1, std::atoi(a[k + 1].c_str()));
            }
            auto counts = std::make_shared<std::vector<int>>();
            Automation::AddFrameCheck("viewport grid over blue", frames, [this, counts, frames, maxLimit, diffLimit](uint32_t, uint32_t, std::string& e) {
                const auto fb = m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr;
                uint32_t bw = 0, bh = 0;
                const uint32_t below = EditorGrid::GetLastBelowTexture(bw, bh);
                if (!fb || !below || bw == 0 || bh == 0) { e = "no viewport image / grid composite"; return false; }
                const int w = (int)bw, h = (int)bh;
                std::vector<uint8_t> fin((size_t)w * h * 4), bel((size_t)w * h * 4);
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, 0, 0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)fin.size(), fin.data());
                glGetTextureSubImage(below, 0, 0, 0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)bel.size(), bel.data());
                // Does the exact depth show a single surface of the pixel (the gap between the cubes and an object's edge are mixed pixels: the
                // grid may correctly show from behind there, not counted)
                std::vector<float> range;
                if (const uint32_t er = EditorGrid::GetLastExactRange())
                {
                    range.resize((size_t)w * h * 2);
                    glGetTextureSubImage(er, 0, 0, 0, 0, w, h, 1, GL_RG, GL_FLOAT, (GLsizei)(range.size() * sizeof(float)), range.data());
                }
                std::vector<uint8_t> blue((size_t)w * h);
                for (size_t i = 0; i < blue.size(); ++i)
                {
                    const int r = bel[i * 4], g = bel[i * 4 + 1], b = bel[i * 4 + 2];
                    bool single = true;
                    if (!range.empty())
                        single = range[i * 2] < 1e29f && range[i * 2 + 1] <= range[i * 2] * 1.01f + 0.01f;
                    blue[i] = (b > 110 && b - r > 60 && b - g > 40 && single) ? 1 : 0;
                }
                int count = 0;
                for (int y = 3; y < h - 3; ++y)
                    for (int x = 3; x < w - 3; ++x)
                    {
                        bool inside = true;
                        for (int dy = -3; dy <= 3 && inside; ++dy)
                            for (int dx = -3; dx <= 3 && inside; ++dx)
                                inside = blue[(size_t)(y + dy) * w + (x + dx)] != 0;
                        if (!inside)
                            continue;
                        const size_t i = ((size_t)y * w + x) * 4;
                        int d = 0;
                        for (int c = 0; c < 3; ++c)
                            d = std::max(d, std::abs((int)fin[i + c] - (int)bel[i + c]));
                        count += d > diffLimit ? 1 : 0;
                    }
                counts->push_back(count);
                if ((int)counts->size() < frames)
                    return true;
                int total = 0, worst = 0;
                for (int c : *counts)
                {
                    total += c;
                    worst = std::max(worst, c);
                }
                char line[200];
                std::snprintf(line, sizeof(line), "GRID OVER BLUE %d frames: total %d, max %d pixels per frame changed by the grid more than %d levels",
                              frames, total, worst, diffLimit);
                Automation::Report(line);
                if (maxLimit >= 0 && worst > maxLimit) { e = std::string("grid drawn over the objects: ") + line; return false; }
                return true;
            });
            return true;
        });
        // viewport_line_flicker <frames> u0 v0 u1 v1 [mean% x] [max% y] (214): the excess energy relative to its surroundings of the red axis
        // line in the region (the red excess over green in linear space) within ±6 rows of the peak in every column; the relative second
        // difference of the column mean over the frames. While the camera moves away and the line slides on screen its brightness must stay
        // constant (with the old profile it changed by 5-10 %, at most 24 % from frame to frame)
        Automation::RegisterCommand("viewport_line_flicker", [this](const Args& a, std::string& err) {
            if (a.size() < 6 || !m_ViewportPanel || !m_ViewportPanel->GetFramebuffer()) { err = "viewport_line_flicker <frames> u0 v0 u1 v1 [mean% x] [max% y] [wmean% x] [wmax% y]"; return false; }
            const int frames = std::max(3, std::atoi(a[1].c_str()));
            const float u0 = std::stof(a[2]), v0 = std::stof(a[3]), u1 = std::stof(a[4]), v1 = std::stof(a[5]);
            float meanLimit = -1.0f, maxLimit = -1.0f, wMeanLimit = -1.0f, wMaxLimit = -1.0f;
            for (size_t k = 6; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "mean%") meanLimit = std::stof(a[k + 1]);
                else if (a[k] == "max%") maxLimit = std::stof(a[k + 1]);
                else if (a[k] == "wmean%") wMeanLimit = std::stof(a[k + 1]);
                else if (a[k] == "wmax%") wMaxLimit = std::stof(a[k + 1]);
            }
            // Besides the energy, the line's visible thickness (214, second part): the RMS width of the excess red in the column around its
            // centre of mass. If the line goes back and forth between 3 full pixels and "2 full + 2 half" pixels as it slides subpixel on
            // screen, the width changes
            auto energies = std::make_shared<std::vector<double>>();
            auto widths = std::make_shared<std::vector<double>>();
            Automation::AddFrameCheck("viewport line flicker", frames, [this, energies, widths, frames, u0, v0, u1, v1, meanLimit, maxLimit, wMeanLimit, wMaxLimit](uint32_t, uint32_t, std::string& e) {
                const auto fb = m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr;
                if (!fb) { e = "no viewport image"; return false; }
                const auto& spec = fb->GetSpecification();
                const int x0 = (int)(u0 * spec.Width), y0 = (int)(v0 * spec.Height);
                const int w = std::max(1, (int)((u1 - u0) * spec.Width)), h = std::max(13, (int)((v1 - v0) * spec.Height));
                std::vector<uint8_t> px((size_t)w * h * 4);
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, x0, y0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
                auto lin = [](uint8_t v) { const double c = v / 255.0; return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
                std::vector<double> red((size_t)w * h);
                for (size_t i = 0; i < red.size(); ++i)
                    red[i] = lin(px[i * 4]) - lin(px[i * 4 + 1]);
                double total = 0.0, widthSum = 0.0;
                int columns = 0;
                for (int x = 0; x < w; ++x)
                {
                    int peak = 0;
                    for (int y = 1; y < h; ++y)
                        if (red[(size_t)y * w + x] > red[(size_t)peak * w + x])
                            peak = y;
                    if (red[(size_t)peak * w + x] < 0.05)
                        continue;
                    std::vector<double> bg;
                    for (int d = 7; d <= 12; ++d)
                    {
                        if (peak - d >= 0) bg.push_back(red[(size_t)(peak - d) * w + x]);
                        if (peak + d < h) bg.push_back(red[(size_t)(peak + d) * w + x]);
                    }
                    std::sort(bg.begin(), bg.end());
                    const double base = bg.empty() ? 0.0 : bg[bg.size() / 2];
                    double sum = 0.0, sy = 0.0, syy = 0.0;
                    for (int y = std::max(0, peak - 6); y <= std::min(h - 1, peak + 6); ++y)
                    {
                        const double v = std::max(0.0, red[(size_t)y * w + x] - base);
                        sum += v;
                        sy += v * (y - peak);
                        syy += v * (y - peak) * (y - peak);
                    }
                    total += sum;
                    if (sum > 1e-6)
                    {
                        const double m = sy / sum;
                        widthSum += std::sqrt(std::max(0.0, syy / sum - m * m));
                    }
                    ++columns;
                }
                if (columns == 0) { e = "no red line in the region"; return false; }
                energies->push_back(total / columns);
                widths->push_back(widthSum / columns);
                if ((int)energies->size() < frames)
                    return true;
                auto wobble = [](const std::vector<double>& en, double& mean, double& worst) {
                    mean = 0.0;
                    worst = 0.0;
                    for (size_t i = 1; i + 1 < en.size(); ++i)
                    {
                        const double d2 = std::abs(en[i + 1] - 2.0 * en[i] + en[i - 1]) / std::max(en[i], 1e-9) * 100.0;
                        mean += d2;
                        worst = std::max(worst, d2);
                    }
                    mean /= (double)(en.size() - 2);
                };
                double mean, worst, wMean, wWorst;
                wobble(*energies, mean, worst);
                wobble(*widths, wMean, wWorst);
                char line[256];
                std::snprintf(line, sizeof(line), "LINE FLICKER %d frames: energy %.3f, second difference mean %.2f%%, max %.2f%%; width %.3f px, second difference mean %.2f%%, max %.2f%%",
                              frames, (*energies)[0], mean, worst, (*widths)[0], wMean, wWorst);
                Automation::Report(line);
                if ((meanLimit >= 0.0f && mean > meanLimit) || (maxLimit >= 0.0f && worst > maxLimit)) { e = std::string("line flicker over the limit: ") + line; return false; }
                if ((wMeanLimit >= 0.0f && wMean > wMeanLimit) || (wMaxLimit >= 0.0f && wWorst > wMaxLimit)) { e = std::string("line width wobble over the limit: ") + line; return false; }
                return true;
            });
            return true;
        });
        // viewport_route <upscaler> <sharpener|none> (310): the upscaling route the Viewport resolved in the last frame. Temporal AA + a
        // spatial upscaler: the AA's temporal upscaler does the magnification (TAA -> TAAU, FSR AA -> FSR 2), and NIS / FSR 1 / CAS only
        // sharpen
        Automation::RegisterCommand("viewport_route", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ViewportPanel) { err = "viewport_route <upscaler> <sharpener|none>"; return false; }
            auto norm = [](std::string s) {
                std::string o;
                for (char ch : s)
                    if (std::isalnum((unsigned char)ch))
                        o += (char)std::tolower((unsigned char)ch);
                return o;
            };
            auto name = [](UpscalerMode m) { return m == UpscalerMode::None ? std::string("none") : std::string(AntiAliasing::GetUpscalerInfo(m).Name); };
            const PostProcessStack& stack = m_ViewportPanel->GetPostProcessStack();
            const std::string up = name(stack.GetResolvedUpscaler()), sh = name(stack.GetSpatialSharpener());
            Automation::Report("ROUTE upscaler " + up + ", sharpener " + sh);
            if (norm(up) != norm(a[1]) || norm(sh) != norm(a[2])) { err = "route is " + up + " + " + sh; return false; }
            return true;
        });
        // viewport_motion_blink <frames> u0 v0 u1 v1 [blue] [max x] (310): while the camera moves (together with camera_fly), the visibility of
        // thin gaps in the region (the brightest of the 5x5 neighbourhood - the pixel; blue: only within 2 pixels of blue surfaces) in 12x12
        // cells; the second difference of the cell value over the frames = blinking while going back and forth (old TAA + NIS 0.34, TAAU 0.15)
        // viewport_gap_dip mark|expect u0 v0 u1 v1 [<cond>] (286): the local brightness minima along the rows on the blue surfaces in the region
        // (between the cubes, a seam) are marked (mark: in the reference mode, e.g. SSAA); expect measures the mean dip at the same points (the
        // mean of the two sides - the darkest of the middle 3 pixels). The visibility of the gaps from afar: how much of native TAA TAA + NIS
        // reaches
        Automation::RegisterCommand("viewport_gap_dip", [this](const Args& a, std::string& err) {
            static std::vector<std::pair<int, int>> s_Gaps;
            static int s_W = 0, s_H = 0;
            if (a.size() < 6 || !m_ViewportPanel || !m_ViewportPanel->GetFramebuffer()) { err = "viewport_gap_dip mark|expect u0 v0 u1 v1 [cond]"; return false; }
            const auto& fb = m_ViewportPanel->GetFramebuffer();
            const auto& spec = fb->GetSpecification();
            const int x0 = std::clamp((int)(std::stof(a[2]) * spec.Width), 0, (int)spec.Width - 1);
            const int y0 = std::clamp((int)(std::stof(a[3]) * spec.Height), 0, (int)spec.Height - 1);
            const int x1 = std::clamp((int)(std::stof(a[4]) * spec.Width), x0 + 1, (int)spec.Width);
            const int y1 = std::clamp((int)(std::stof(a[5]) * spec.Height), y0 + 1, (int)spec.Height);
            const int w = x1 - x0, h = y1 - y0;
            std::vector<uint8_t> px((size_t)w * h * 4);
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, x0, y0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
            auto lum = [&](int x, int y) {
                const uint8_t* p = &px[((size_t)y * w + x) * 4];
                return 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
            };
            auto blue = [&](int x, int y) {
                const uint8_t* p = &px[((size_t)y * w + x) * 4];
                return (int)p[2] - std::max((int)p[0], (int)p[1]) > 40;
            };
            if (a[1] == "mark")
            {
                s_Gaps.clear();
                s_W = w;
                s_H = h;
                for (int y = 0; y < h; ++y)
                {
                    int bx0 = -1, bx1 = -1, nb = 0;
                    for (int x = 0; x < w; ++x)
                        if (blue(x, y)) { if (bx0 < 0) bx0 = x; bx1 = x; ++nb; }
                    if (nb <= 12)
                        continue;
                    for (int x = bx0 + 2; x <= bx1 - 2; ++x)
                    {
                        const float l = lum(x, y), side = 0.5f * (lum(x - 2, y) + lum(x + 2, y));
                        if (l < lum(x - 1, y) && l <= lum(x + 1, y) && side - l > 6.0f)
                            s_Gaps.emplace_back(x, y);
                    }
                }
                // The region's size too: a run under heavy load once marked 148 gaps instead of 140 and failed; the size tells whether the
                // viewport had another size then
                Automation::Report("GAPS marked " + std::to_string(s_Gaps.size()) + " in " + std::to_string(w) + "x" + std::to_string(h) + " pixels of a " +
                                   std::to_string(spec.Width) + "x" + std::to_string(spec.Height) + " viewport");
                if (s_Gaps.empty()) { err = "no gaps found"; return false; }
                return true;
            }
            if (a[1] != "expect" || a.size() < 7) { err = "viewport_gap_dip mark|expect u0 v0 u1 v1 [cond]"; return false; }
            if (w != s_W || h != s_H || s_Gaps.empty()) { err = "region differs from the marked one"; return false; }
            double sum = 0.0;
            for (const auto& [x, y] : s_Gaps)
            {
                const float m = std::min(lum(x - 1, y), std::min(lum(x, y), lum(x + 1, y)));
                sum += std::max(0.0f, 0.5f * (lum(x - 2, y) + lum(x + 2, y)) - m);
            }
            const float dip = (float)(sum / (double)s_Gaps.size());
            char line[96];
            std::snprintf(line, sizeof(line), "GAP DIP %.2f (%zu gaps)", dip, s_Gaps.size());
            Automation::Report(line);
            // ">last*v": larger than v times the dip the previous expect measured (two modes in the same run; the sky / a time difference
            // does not affect the ratio)
            static float s_LastDip = -1.0f;
            const std::string& cond = a[6];
            bool ok;
            if (cond.rfind(">last*", 0) == 0)
                ok = s_LastDip > 0.0f && dip > s_LastDip * std::stof(cond.substr(6));
            else
            {
                const float v = std::stof(cond.substr(cond[0] == '>' || cond[0] == '<' ? 1 : 0));
                ok = cond[0] == '<' ? dip < v : dip > v;
            }
            if (!ok) err = "gap dip " + std::to_string(dip) + (s_LastDip > 0.0f ? " (previous " + std::to_string(s_LastDip) + ")" : std::string());
            s_LastDip = dip;
            return ok;
        });
        Automation::RegisterCommand("viewport_motion_blink", [this](const Args& a, std::string& err) {
            if (a.size() < 6 || !m_ViewportPanel || !m_ViewportPanel->GetFramebuffer()) { err = "viewport_motion_blink <frames> u0 v0 u1 v1 [blue] [max x]"; return false; }
            const int frames = std::max(3, std::atoi(a[1].c_str()));
            const float u0 = std::stof(a[2]), v0 = std::stof(a[3]), u1 = std::stof(a[4]), v1 = std::stof(a[5]);
            bool blueOnly = false;
            float limit = -1.0f;
            for (size_t k = 6; k < a.size(); ++k)
            {
                if (a[k] == "blue") blueOnly = true;
                else if (a[k] == "max" && k + 1 < a.size()) limit = std::stof(a[++k]);
            }
            auto cells = std::make_shared<std::vector<std::vector<float>>>();
            Automation::AddFrameCheck("viewport motion blink", frames, [this, cells, frames, u0, v0, u1, v1, blueOnly, limit](uint32_t, uint32_t, std::string& e) {
                const auto fb = m_ViewportPanel ? m_ViewportPanel->GetFramebuffer() : nullptr;
                if (!fb) { e = "no viewport image"; return false; }
                const auto& spec = fb->GetSpecification();
                const int x0 = (int)(u0 * spec.Width), y0 = (int)(v0 * spec.Height);
                const int w = std::max(12, (int)((u1 - u0) * spec.Width)), h = std::max(12, (int)((v1 - v0) * spec.Height));
                std::vector<uint8_t> px((size_t)w * h * 4);
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, x0, y0, 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
                std::vector<float> lum((size_t)w * h);
                std::vector<uint8_t> blue((size_t)w * h);
                for (size_t i = 0; i < lum.size(); ++i)
                {
                    const float r = px[i * 4], g = px[i * 4 + 1], b = px[i * 4 + 2];
                    lum[i] = (r + g + b) / 3.0f;
                    blue[i] = (b - std::max(r, g)) > 40.0f;
                }
                const int cw = w / 12, ch = h / 12;
                std::vector<float> cell((size_t)cw * ch, 0.0f);
                for (int y = 0; y < ch * 12; ++y)
                    for (int x = 0; x < cw * 12; ++x)
                    {
                        float mx = 0.0f;
                        bool nearBlue = !blueOnly;
                        for (int dy = -2; dy <= 2; ++dy)
                            for (int dx = -2; dx <= 2; ++dx)
                            {
                                const int sx = std::clamp(x + dx, 0, w - 1), sy = std::clamp(y + dy, 0, h - 1);
                                mx = std::max(mx, lum[(size_t)sy * w + sx]);
                                if (!nearBlue && x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h && blue[(size_t)(y + dy) * w + x + dx])
                                    nearBlue = true;
                            }
                        if (nearBlue)
                            cell[(size_t)(y / 12) * cw + x / 12] += (mx - lum[(size_t)y * w + x]) / 144.0f;
                    }
                cells->push_back(std::move(cell));
                if ((int)cells->size() < frames)
                    return true;
                const auto& c = *cells;
                double sum = 0.0, vis = 0.0;
                size_t n = 0, over3 = 0;
                for (size_t f = 1; f + 1 < c.size(); ++f)
                    for (size_t i = 0; i < c[f].size(); ++i)
                    {
                        const double d2 = std::abs(c[f + 1][i] - 2.0 * c[f][i] + c[f - 1][i]);
                        sum += d2;
                        over3 += d2 > 3.0;
                        vis += c[f][i];
                        ++n;
                    }
                char line[240];
                std::snprintf(line, sizeof(line), "MOTION BLINK %d frames (%ux%u image): second difference mean %.3f (cells > 3: %.2f%%), mean gap visibility %.2f",
                              frames, spec.Width, spec.Height, sum / std::max<size_t>(1, n), 100.0 * (double)over3 / (double)std::max<size_t>(1, n),
                              vis / std::max<size_t>(1, n));
                Automation::Report(line);
                if (limit >= 0.0f && sum / std::max<size_t>(1, n) > limit) { e = std::string("motion blink over the limit: ") + line; return false; }
                return true;
            });
            return true;
        });
        // image_seq_trail <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [max <n>] (324): compares two recording sequences (record_start
        // png fixed, the same inputs: first the reference without anti-aliasing, then the mode tried). Where the reference is flat (a 5x5
        // range < 16), a pixel deviating by more than 28 levels = a trail a moving object left / blotches in the shadow (edges do not
        // count: anti-aliasing changes them anyway). The mean and the maximum count per frame are reported; if max is given, FAIL when the
        // mean exceeds it
        // image_seq_edges <ref prefix> <test prefix> <first> <last> x0 y0 x1 y1 [diff n] [max m] [ref_frame N] [all 1] (309):
        // screenshot_frames sequences (prefix_N.png, with the same inputs first the reference, then the mode tried). In the reference's
        // edge band (a local gradient > 24, widened by 1 pixel) the number of pixels where the test image deviates from the reference by
        // more than diff levels (default 8): stairs / notches on a moving object's edge. ref_frame N: every frame is compared with the
        // reference's N-th frame (292: a settled frame of the same recording); all 1: no edge band is searched, all the pixels in the
        // region. The mean and the maximum per frame; if max is given, FAIL when the mean exceeds it
        Automation::RegisterCommand("image_seq_edges", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_edges <ref prefix> <test prefix> <first> <last> x0 y0 x1 y1 [diff n] [max m]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            int diffLimit = 8, refFrame = -1;
            bool all = false;
            float limit = -1.0f;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "diff") diffLimit = std::max(1, std::atoi(a[k + 1].c_str()));
                else if (a[k] == "ref_frame") refFrame = std::atoi(a[k + 1].c_str());
                else if (a[k] == "all") all = std::atoi(a[k + 1].c_str()) != 0;
            }
            auto load = [](const std::string& prefix, int f, int& w, int& h) {
                const std::string p = prefix + "_" + std::to_string(f) + ".png";
                int n = 0;
                unsigned char* d = stbi_load(p.c_str(), &w, &h, &n, 3);
                std::vector<int> out;
                if (d)
                {
                    out.resize((size_t)w * h);
                    for (size_t i = 0; i < out.size(); ++i)
                        out[i] = (int)std::lround((d[i * 3] + d[i * 3 + 1] + d[i * 3 + 2]) / 3.0);
                    stbi_image_free(d);
                }
                return out;
            };
            double sum = 0.0;
            int worst = 0, frames = 0;
            for (int f = first; f <= last; ++f)
            {
                int wr = 0, hr = 0, wt = 0, ht = 0;
                const auto r = load(a[1], refFrame >= 0 ? refFrame : f, wr, hr), t = load(a[2], f, wt, ht);
                if (r.empty() || t.empty() || wr != wt || hr != ht) { err = "missing or mismatched frame " + std::to_string(f); return false; }
                const int bx0 = std::clamp(x0, 1, wr - 2), bx1 = std::clamp(x1, 1, wr - 2), by0 = std::clamp(y0, 1, hr - 2), by1 = std::clamp(y1, 1, hr - 2);
                auto grad = [&](int x, int y) {
                    const int c = r[(size_t)y * wr + x];
                    return std::max(std::abs(r[(size_t)y * wr + x + 1] - c), std::abs(r[(size_t)(y + 1) * wr + x] - c));
                };
                int count = 0;
                for (int y = by0; y < by1; ++y)
                    for (int x = bx0; x < bx1; ++x)
                    {
                        bool edge = all;
                        for (int dy = -1; dy <= 1 && !edge; ++dy)
                            for (int dx = -1; dx <= 1 && !edge; ++dx)
                                edge = grad(std::clamp(x + dx, 0, wr - 2), std::clamp(y + dy, 0, hr - 2)) > 24;
                        if (edge && std::abs(t[(size_t)y * wr + x] - r[(size_t)y * wr + x]) > diffLimit)
                            ++count;
                    }
                sum += count;
                worst = std::max(worst, count);
                ++frames;
            }
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ EDGES %d frames: mean %.1f, max %d edge pixels more than %d levels off the reference", frames, sum / std::max(frames, 1), worst, diffLimit);
            Automation::Report(line);
            if (limit >= 0.0f && sum / std::max(frames, 1) > limit) { err = std::string("edge deviation over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_mean_hf <dir> <first> <last> x0 y0 x1 y1 [max v]: the high frequency of the region in the mean of the recorded frames
        // (record_start) (the mean absolute value of the brightness's horizontal and vertical second difference, in levels). The eye
        // merges the frames: a jitter shifting every frame vanishes in the mean, a pattern fixed to the screen remains (336: the ±1-level
        // diagonal pattern in the sky)
        Automation::RegisterCommand("image_seq_mean_hf", [](const Args& a, std::string& err) {
            if (a.size() < 8) { err = "image_seq_mean_hf <dir> <first> <last> x0 y0 x1 y1 [max v]"; return false; }
            std::error_code ec;
            std::filesystem::path dir = a[1];
            for (const auto& e : std::filesystem::directory_iterator(a[1], ec))
                if (e.is_directory() && e.path().filename().string().rfind("Recording_", 0) == 0 &&
                    (dir == std::filesystem::path(a[1]) || e.path().filename() > dir.filename()))
                    dir = e.path();
            const int first = std::atoi(a[2].c_str()), last = std::atoi(a[3].c_str());
            const int x0 = std::atoi(a[4].c_str()), y0 = std::atoi(a[5].c_str()), x1 = std::atoi(a[6].c_str()), y1 = std::atoi(a[7].c_str());
            float limit = -1.0f;
            for (size_t k = 8; k + 1 < a.size(); k += 2)
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
            const int rw = x1 - x0, rh = y1 - y0;
            if (rw < 3 || rh < 3 || last < first) { err = "bad region or frame range"; return false; }
            std::vector<double> mean((size_t)rw * rh, 0.0);
            int frames = 0;
            for (int f = first; f <= last; ++f)
            {
                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06d.png", f);
                int w = 0, h = 0, n = 0;
                unsigned char* d = stbi_load((dir / name).string().c_str(), &w, &h, &n, 3);
                if (!d)
                    continue;
                if (x1 <= w && y1 <= h)
                {
                    for (int y = 0; y < rh; ++y)
                        for (int x = 0; x < rw; ++x)
                        {
                            const unsigned char* px = d + ((size_t)(y0 + y) * w + (x0 + x)) * 3;
                            mean[(size_t)y * rw + x] += (px[0] + px[1] + px[2]) / 3.0;
                        }
                    ++frames;
                }
                stbi_image_free(d);
            }
            if (frames == 0) { err = "no frames"; return false; }
            for (auto& v : mean) v /= frames;
            double hsum = 0.0, vsum = 0.0;
            for (int y = 0; y < rh; ++y)
                for (int x = 1; x + 1 < rw; ++x)
                    hsum += std::abs(mean[(size_t)y * rw + x + 1] - 2.0 * mean[(size_t)y * rw + x] + mean[(size_t)y * rw + x - 1]);
            for (int y = 1; y + 1 < rh; ++y)
                for (int x = 0; x < rw; ++x)
                    vsum += std::abs(mean[(size_t)(y + 1) * rw + x] - 2.0 * mean[(size_t)y * rw + x] + mean[(size_t)(y - 1) * rw + x]);
            const double hf = 0.5 * (hsum / ((double)rh * (rw - 2)) + vsum / ((double)(rh - 2) * rw));
            char line[160];
            std::snprintf(line, sizeof(line), "SEQ MEAN HF %d frames: %.3f", frames, hf);
            Automation::Report(line);
            if (limit >= 0.0f && hf > limit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_changes <prefix|recording folder> <first> <last> x0 y0 x1 y1 [diff n] [max m]: in a screenshot_frames sequence
        // (prefix_N.png) or a record_start png recording, the maximum and the total of the number of pixels in the region changing by more than
        // n levels (default 8) between two consecutive frames; if max is given, FAIL when the maximum exceeds it (356: while the camera was
        // still the cube's edge against the sky flashed every fourth frame)
        Automation::RegisterCommand("image_seq_changes", [](const Args& a, std::string& err) {
            if (a.size() < 8) { err = "image_seq_changes <prefix> <first> <last> x0 y0 x1 y1 [diff n] [max m]"; return false; }
            const int first = std::atoi(a[2].c_str()), last = std::atoi(a[3].c_str());
            const int x0 = std::atoi(a[4].c_str()), y0 = std::atoi(a[5].c_str()), x1 = std::atoi(a[6].c_str()), y1 = std::atoi(a[7].c_str());
            int diffLimit = 8;
            long limit = -1;
            for (size_t k = 8; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "diff") diffLimit = std::max(1, std::atoi(a[k + 1].c_str()));
                else if (a[k] == "max") limit = std::atol(a[k + 1].c_str());
            }
            // If <prefix> is a folder, the frame_NNNNNN.png frames in record_start's (png) newest Recording_* subfolder are read: the
            // recording reads every frame and, unlike screenshot_frames, writes only the Game view and not the window (347: the
            // transition glitch test)
            std::string recordingDir;
            {
                std::error_code ec;
                if (std::filesystem::is_directory(a[1], ec))
                {
                    for (const auto& entry : std::filesystem::directory_iterator(a[1], ec))
                        if (entry.is_directory() && entry.path().filename().string().rfind("Recording_", 0) == 0 &&
                            entry.path().string() > recordingDir)
                            recordingDir = entry.path().string();
                    if (recordingDir.empty()) { err = "no Recording_* folder in " + a[1]; return false; }
                }
            }
            auto framePath = [&](int f) {
                if (recordingDir.empty())
                    return a[1] + "_" + std::to_string(f) + ".png";
                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06d.png", f);
                return (std::filesystem::path(recordingDir) / name).string();
            };
            std::vector<unsigned char> prev;
            int pw = 0, ph = 0;
            long worst = 0, total = 0;
            int worstFrame = -1, pairs = 0;
            for (int f = first; f <= last; ++f)
            {
                int w = 0, h = 0, n = 0;
                unsigned char* d = stbi_load(framePath(f).c_str(), &w, &h, &n, 1);
                if (!d)
                {
                    prev.clear();
                    continue;
                }
                std::vector<unsigned char> cur(d, d + (size_t)w * h);
                stbi_image_free(d);
                if (!prev.empty() && w == pw && h == ph)
                {
                    long count = 0;
                    for (int y = std::max(y0, 0); y < std::min(y1, h); ++y)
                        for (int x = std::max(x0, 0); x < std::min(x1, w); ++x)
                        {
                            const size_t i = (size_t)y * w + x;
                            if (std::abs((int)cur[i] - (int)prev[i]) > diffLimit)
                                ++count;
                        }
                    total += count;
                    ++pairs;
                    if (count > worst) { worst = count; worstFrame = f; }
                }
                prev.swap(cur);
                pw = w;
                ph = h;
            }
            if (pairs == 0) { err = "no frame pairs"; return false; }
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ CHANGES frames %d-%d: most %ld pixels (frame %d), total %ld over %d pairs (> %d levels)", first, last, worst, worstFrame, total, pairs, diffLimit);
            Automation::Report(line);
            if (limit >= 0 && worst > limit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_flips <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 [max %]: in two screenshot_frames sequences (the same camera path: the
        // reference SSAA, the mode tested), the per-frame share of pixels in the region whose difference from the reference changed by more than
        // 8 levels in opposite directions over two consecutive frames (flickering back and forth) (344: with FSR AA + NIS the texture lines of
        // the far wall flickered while orbiting with a right click)
        Automation::RegisterCommand("image_seq_flips", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_flips <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 [max %]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float limit = -1.0f;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
            const int rw = x1 - x0, rh = y1 - y0;
            if (rw <= 0 || rh <= 0) { err = "empty region"; return false; }
            long flips = 0, pixels = 0;
            int frames = 0;
            std::vector<float> e0, e1, e2;
            int have = 0;
            for (int f = first; f <= last; ++f)
            {
                int w = 0, h = 0, n = 0, tw = 0, th = 0, tn = 0;
                unsigned char* r = stbi_load((a[1] + "_" + std::to_string(f) + ".png").c_str(), &w, &h, &n, 1);
                unsigned char* t = stbi_load((a[2] + "_" + std::to_string(f) + ".png").c_str(), &tw, &th, &tn, 1);
                if (!r || !t || w != tw || h != th || x1 > w || y1 > h)
                {
                    if (r) stbi_image_free(r);
                    if (t) stbi_image_free(t);
                    have = 0;
                    continue;
                }
                std::vector<float> e((size_t)rw * rh);
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                    {
                        const size_t i = (size_t)(y + y0) * w + (x + x0);
                        e[(size_t)y * rw + x] = (float)t[i] - (float)r[i];
                    }
                stbi_image_free(r);
                stbi_image_free(t);
                e0.swap(e1);
                e1.swap(e2);
                e2.swap(e);
                have = std::min(have + 1, 3);
                if (have < 3)
                    continue;
                for (size_t i = 0; i < e2.size(); ++i)
                {
                    const float d1 = e1[i] - e0[i], d2 = e2[i] - e1[i];
                    if (std::abs(d1) > 8.0f && std::abs(d2) > 8.0f && ((d1 > 0.0f) != (d2 > 0.0f)))
                        ++flips;
                }
                pixels += (long)e2.size();
                ++frames;
            }
            if (frames == 0 || pixels == 0) { err = "no frames"; return false; }
            const double pct = 100.0 * (double)flips / (double)pixels;
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ FLIPS frames %d-%d: %.4f %% of the region per frame (%ld flips in %d frames)", first, last, pct, flips, frames);
            Automation::Report(line);
            if (limit >= 0.0f && pct > limit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_brighter <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 diff d [max p]: in two screenshot_frames sequences of the same camera
        // path (prefix_N.png), the share of the region's pixels at least d levels brighter than the reference, per frame, the mean reported
        // (374: walking toward a wall, its top edge showed a light dashed line against SSAA's: the edge's history lagged behind the edge)
        Automation::RegisterCommand("image_seq_brighter", [](const Args& a, std::string& err) {
            if (a.size() < 11 || a[9] != "diff") { err = "image_seq_brighter <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 diff d [max p]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            const double d = std::atof(a[10].c_str());
            float limit = -1.0f;
            for (size_t k = 11; k + 1 < a.size(); k += 2)
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
            double shareSum = 0.0;
            int frames = 0;
            for (int f = first; f <= last; ++f)
            {
                int rw = 0, rh = 0, rn = 0, tw = 0, th = 0, tn = 0;
                unsigned char* r = stbi_load((a[1] + "_" + std::to_string(f) + ".png").c_str(), &rw, &rh, &rn, 3);
                unsigned char* t = stbi_load((a[2] + "_" + std::to_string(f) + ".png").c_str(), &tw, &th, &tn, 3);
                if (r && t && rw == tw && rh == th)
                {
                    long count = 0, total = 0;
                    for (int y = std::max(y0, 0); y < std::min(y1, rh); ++y)
                        for (int x = std::max(x0, 0); x < std::min(x1, rw); ++x)
                        {
                            const unsigned char* pr = r + ((size_t)y * rw + x) * 3;
                            const unsigned char* pt = t + ((size_t)y * tw + x) * 3;
                            const double lr = 0.299 * pr[0] + 0.587 * pr[1] + 0.114 * pr[2], lt = 0.299 * pt[0] + 0.587 * pt[1] + 0.114 * pt[2];
                            count += lt - lr >= d ? 1 : 0;
                            ++total;
                        }
                    if (total > 0)
                    {
                        shareSum += 100.0 * (double)count / (double)total;
                        ++frames;
                    }
                }
                if (r) stbi_image_free(r);
                if (t) stbi_image_free(t);
            }
            if (frames == 0) { err = "no frames"; return false; }
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ BRIGHTER frames %d-%d: %.4f %% of the region per frame at least %.0f levels brighter than the reference", first, last, shareSum / frames, d);
            Automation::Report(line);
            if (limit >= 0.0f && shareSum / frames > limit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_gap_dip <refPrefix> <prefix[,prefix...]> <first> <last> x0 y0 x1 y1 [blue] [min r] [each r] [jump r]: in two screenshot_frames sequences (prefix_N.png; the
        // same camera path, for example SSAA and the mode tested) the darkness of the thin vertical dark lines in the region (pixels darker by more
        // than 12 levels than the ±2 pixels on both sides in the reference: between the pyramid's cubes); in the tested mode the line may shift by
        // ±1 pixel. The total darkness ratio over all frames is reported (352: while going back and forth the gaps faded and blinked). blue: both
        // sides of the line are blue in the reference (the pyramid's cubes). jump: the frame-to-frame blink of the darkness ratio (each frame's ratio
        // against the mean of its two neighbours, averaged; 397: the gaps blinked while a shot's smoke was over them), at most r
        Automation::RegisterCommand("image_seq_gap_dip", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_gap_dip <refPrefix> <prefix[,prefix...]> <first> <last> x0 y0 x1 y1 [blue] [min r] [each r] [jump r]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float limit = -1.0f, eachLimit = -1.0f, jumpLimit = -1.0f;
            bool blue = false;
            for (size_t k = 9; k < a.size(); ++k)
            {
                if (a[k] == "blue") blue = true;
                else if (a[k] == "min" && k + 1 < a.size()) limit = (float)std::atof(a[++k].c_str());
                else if (a[k] == "each" && k + 1 < a.size()) eachLimit = (float)std::atof(a[++k].c_str());
                else if (a[k] == "jump" && k + 1 < a.size()) jumpLimit = (float)std::atof(a[++k].c_str());
            }
            // Several tested sequences (the same path recorded at different jitter phases, separated by commas): the ratio over all of
            // them (the mean) and the worst one are reported; "min" applies to the mean, "each" to every sequence
            std::vector<std::string> prefixes;
            for (size_t p0 = 0; p0 <= a[2].size();)
            {
                const size_t comma = std::min(a[2].find(',', p0), a[2].size());
                if (comma > p0)
                    prefixes.push_back(a[2].substr(p0, comma - p0));
                p0 = comma + 1;
            }
            double refAll = 0.0, testAll = 0.0, worst = 1e9, jumpSum = 0.0;
            long gaps = 0, jumpCount = 0;
            int frames = 0, worstIndex = -1;
            for (size_t s = 0; s < prefixes.size(); ++s)
            {
                double refSum = 0.0, testSum = 0.0;
                std::vector<double> frameRatio;   // each frame's darkness ratio (-1: the frame is missing)
                for (int f = first; f <= last; ++f)
                {
                    const double refBefore = refSum, testBefore = testSum;
                    int rw = 0, rh = 0, rn = 0, tw = 0, th = 0, tn = 0;
                    unsigned char* r = stbi_load((a[1] + "_" + std::to_string(f) + ".png").c_str(), &rw, &rh, &rn, 3);
                    unsigned char* t = stbi_load((prefixes[s] + "_" + std::to_string(f) + ".png").c_str(), &tw, &th, &tn, 3);
                    if (r && t && rw == tw && rh == th)
                    {
                        auto lum = [](const unsigned char* img, int w, int x, int y) {
                            const unsigned char* p = img + ((size_t)y * w + x) * 3;
                            return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2];
                        };
                        for (int y = std::max(y0, 0); y < std::min(y1, rh); ++y)
                            for (int x = std::max(x0, 2); x < std::min(x1, rw - 2); ++x)
                            {
                                const double c = lum(r, rw, x, y), l = lum(r, rw, x - 2, y), rr = lum(r, rw, x + 2, y);
                                if (l - c <= 12.0 || rr - c <= 12.0)
                                    continue;
                                if (blue)
                                {
                                    const unsigned char* pl = r + ((size_t)y * rw + x - 2) * 3;
                                    const unsigned char* pr = r + ((size_t)y * rw + x + 2) * 3;
                                    if (pl[2] < 120 || pl[0] >= 90 || pr[2] < 120 || pr[0] >= 90)
                                        continue;
                                }
                                refSum += 0.5 * (l + rr) - c;
                                const double tmin = std::min(lum(t, tw, x, y), std::min(lum(t, tw, x - 1, y), lum(t, tw, x + 1, y)));
                                testSum += 0.5 * (lum(t, tw, x - 2, y) + lum(t, tw, x + 2, y)) - tmin;
                                ++gaps;
                            }
                        ++frames;
                    }
                    frameRatio.push_back(refSum - refBefore > 0.0 ? (testSum - testBefore) / (refSum - refBefore) : -1.0);
                    if (r) stbi_image_free(r);
                    if (t) stbi_image_free(t);
                }
                for (size_t i = 1; i + 1 < frameRatio.size(); ++i)
                    if (frameRatio[i - 1] >= 0.0 && frameRatio[i] >= 0.0 && frameRatio[i + 1] >= 0.0)
                    {
                        jumpSum += std::abs(frameRatio[i] - 0.5 * (frameRatio[i - 1] + frameRatio[i + 1]));
                        ++jumpCount;
                    }
                if (refSum > 0.0 && testSum / refSum < worst)
                {
                    worst = testSum / refSum;
                    worstIndex = (int)s;
                }
                refAll += refSum;
                testAll += testSum;
            }
            if (frames == 0 || gaps == 0 || refAll <= 0.0) { err = "no frames or no gaps"; return false; }
            char line[320];
            if (prefixes.size() > 1)
                std::snprintf(line, sizeof(line), "SEQ GAP DIP frames %d-%d: %.3f of the reference over %d sequences, worst %.3f (sequence %d) (%ld gap pixels in %d frames)",
                              first, last, testAll / refAll, (int)prefixes.size(), worst, worstIndex, gaps, frames);
            else
                std::snprintf(line, sizeof(line), "SEQ GAP DIP frames %d-%d: %.3f of the reference (%ld gap pixels in %d frames)", first, last, testAll / refAll, gaps, frames);
            Automation::Report(line);
            const double jump = jumpCount > 0 ? jumpSum / (double)jumpCount : 0.0;
            if (jumpLimit >= 0.0f)
            {
                char jline[200];
                std::snprintf(jline, sizeof(jline), "SEQ GAP BLINK frames %d-%d: %.4f (frame-to-frame change of the darkness ratio)", first, last, jump);
                Automation::Report(jline);
                if (jump > jumpLimit) { err = std::string("over the blink limit: ") + jline; return false; }
            }
            if (limit >= 0.0f && testAll / refAll < limit) { err = std::string("under the limit: ") + line; return false; }
            if (eachLimit >= 0.0f && worst < eachLimit) { err = std::string("a sequence is under the limit: ") + line; return false; }
            return true;
        });
        // image_seq_hf_ratio <prefix> <first> <last> x0 y0 x1 y1 ref <n> [min r]: in a screenshot_frames sequence (prefix_N.png), the ratio of
        // every frame's high frequency in the region (the brightness's second difference) to that of the n-th frame; the smallest is reported
        // (341: the Viewport blurring after a sudden turn and sharpening in half a second)
        Automation::RegisterCommand("image_seq_hf_ratio", [](const Args& a, std::string& err) {
            if (a.size() < 10 || a[8] != "ref") { err = "image_seq_hf_ratio <prefix> <first> <last> x0 y0 x1 y1 ref <n> [min r]"; return false; }
            const int first = std::atoi(a[2].c_str()), last = std::atoi(a[3].c_str());
            const int x0 = std::atoi(a[4].c_str()), y0 = std::atoi(a[5].c_str()), x1 = std::atoi(a[6].c_str()), y1 = std::atoi(a[7].c_str());
            const int refIndex = std::atoi(a[9].c_str());
            float limit = -1.0f;
            for (size_t k = 10; k + 1 < a.size(); k += 2)
                if (a[k] == "min") limit = (float)std::atof(a[k + 1].c_str());
            auto hfOf = [&](int idx, double& out) {
                const std::string path = a[1] + "_" + std::to_string(idx) + ".png";
                int w = 0, h = 0, n = 0;
                unsigned char* d = stbi_load(path.c_str(), &w, &h, &n, 3);
                if (!d)
                    return false;
                const int rx1 = std::min(x1, w), ry1 = std::min(y1, h);
                auto lum = [&](int x, int y) { const unsigned char* p = d + ((size_t)y * w + x) * 3; return (p[0] + p[1] + p[2]) / 3.0; };
                double hs = 0.0, vs = 0.0;
                long hn = 0, vn = 0;
                for (int y = y0; y < ry1; ++y)
                    for (int x = x0 + 1; x + 1 < rx1; ++x) { hs += std::abs(lum(x + 1, y) - 2.0 * lum(x, y) + lum(x - 1, y)); ++hn; }
                for (int y = y0 + 1; y + 1 < ry1; ++y)
                    for (int x = x0; x < rx1; ++x) { vs += std::abs(lum(x, y + 1) - 2.0 * lum(x, y) + lum(x, y - 1)); ++vn; }
                stbi_image_free(d);
                out = 0.5 * (hs / std::max(hn, 1L) + vs / std::max(vn, 1L));
                return true;
            };
            double refHF = 0.0;
            if (!hfOf(refIndex, refHF) || refHF <= 0.0) { err = "missing reference frame"; return false; }
            double worst = 1e9;
            int worstFrame = -1;
            for (int f = first; f <= last; ++f)
            {
                double v = 0.0;
                if (!hfOf(f, v))
                    continue;
                if (v / refHF < worst) { worst = v / refHF; worstFrame = f; }
            }
            if (worstFrame < 0) { err = "no frames"; return false; }
            char line[160];
            std::snprintf(line, sizeof(line), "SEQ HF RATIO frames %d-%d: min %.3f (frame %d) of frame %d", first, last, worst, worstFrame, refIndex);
            Automation::Report(line);
            if (limit >= 0.0f && worst < limit) { err = std::string("under the limit: ") + line; return false; }
            return true;
        });
        // expect_drawbuffer_gaps <max>: how many draw buffer lists the renderer set so far with an empty slot below a bound one (GLProfile; Liste 1
        // item 8: radeonsi from Mesa 26.1 lost the outputs after the empty slot)
        Automation::RegisterCommand("expect_drawbuffer_gaps", [](const Args& a, std::string& err) {
            const unsigned int limit = a.size() > 1 ? (unsigned int)std::atoi(a[1].c_str()) : 0u;
            const unsigned int gaps = GLProfile::DrawBufferGapCount();
            char line[160];
            std::snprintf(line, sizeof(line), "DRAWBUFFER GAPS %u draw buffer lists with an empty slot below a bound one", gaps);
            Automation::Report(line);
            if (gaps > limit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_hf_match <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 [min r] [max r]: in two screenshot_frames sequences of the same camera path
        // (prefix_N.png; e.g. SSAA and the mode tested), every frame's high frequency in the region (the brightness's second difference, as
        // image_seq_hf_ratio) over the reference's at the same frame; the smallest and the largest are reported and may be limited (Liste 1 item 13:
        // while turning fast, TAA + NIS kept only a fifth of SSAA's fine detail in the newly seen image; too large a ratio is over-sharpening)
        Automation::RegisterCommand("image_seq_hf_match", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_hf_match <refPrefix> <prefix> <first> <last> x0 y0 x1 y1 [min r] [max r]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float minLimit = -1.0f, maxLimit = -1.0f;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "min") minLimit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "max") maxLimit = (float)std::atof(a[k + 1].c_str());
            }
            auto hfOf = [&](const std::string& prefix, int idx, double& out) {
                const std::string path = prefix + "_" + std::to_string(idx) + ".png";
                int w = 0, h = 0, n = 0;
                unsigned char* d = stbi_load(path.c_str(), &w, &h, &n, 3);
                if (!d)
                    return false;
                const int rx1 = std::min(x1, w), ry1 = std::min(y1, h);
                auto lum = [&](int x, int y) { const unsigned char* p = d + ((size_t)y * w + x) * 3; return (p[0] + p[1] + p[2]) / 3.0; };
                double hs = 0.0, vs = 0.0;
                long hn = 0, vn = 0;
                for (int y = y0; y < ry1; ++y)
                    for (int x = x0 + 1; x + 1 < rx1; ++x) { hs += std::abs(lum(x + 1, y) - 2.0 * lum(x, y) + lum(x - 1, y)); ++hn; }
                for (int y = y0 + 1; y + 1 < ry1; ++y)
                    for (int x = x0; x < rx1; ++x) { vs += std::abs(lum(x, y + 1) - 2.0 * lum(x, y) + lum(x, y - 1)); ++vn; }
                stbi_image_free(d);
                out = 0.5 * (hs / std::max(hn, 1L) + vs / std::max(vn, 1L));
                return true;
            };
            double lo = 1e9, hi = -1e9;
            int loFrame = -1, hiFrame = -1;
            for (int f = first; f <= last; ++f)
            {
                double r = 0.0, t = 0.0;
                if (!hfOf(a[1], f, r) || !hfOf(a[2], f, t) || r <= 0.0)
                    continue;
                const double q = t / r;
                if (q < lo) { lo = q; loFrame = f; }
                if (q > hi) { hi = q; hiFrame = f; }
            }
            if (loFrame < 0) { err = "no frames"; return false; }
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ HF MATCH frames %d-%d: min %.3f (frame %d), max %.3f (frame %d) of the reference", first, last, lo, loFrame, hi, hiFrame);
            Automation::Report(line);
            if (minLimit >= 0.0f && lo < minLimit) { err = std::string("under the limit: ") + line; return false; }
            if (maxLimit >= 0.0f && hi > maxLimit) { err = std::string("over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_line_gain <ref prefix> <test prefix> <first> <last> x0 y0 x1 y1 [mean m] [worst w]: in two screenshot_frames sequences
        // (prefix_N.png) the gain of the reference's fine line pattern in the test: in the pixels of the reference's mid-grey surface
        // (brightness 62-125, closed over 3 pixels and eroded by 3: a surface with its thin dark lines) the band-pass of the picture (Gauss 0.7
        // minus Gauss 1.8) is taken; the gain is sum(test * ref) / sum(ref * ref), 1: the test shows the lines as strongly as the reference.
        // The mean and the smallest of the frames are reported and may be limited (367: the wall top's tile lines fading while flying)
        Automation::RegisterCommand("image_seq_line_gain", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_line_gain <ref prefix> <test prefix> <first> <last> x0 y0 x1 y1 [mean m] [worst w]"; return false; }
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float meanLimit = -1.0f, worstLimit = -1.0f;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "mean") meanLimit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "worst") worstLimit = (float)std::atof(a[k + 1].c_str());
            }
            const int rw = x1 - x0, rh = y1 - y0;
            if (rw < 16 || rh < 16) { err = "region too small"; return false; }
            auto load = [&](const std::string& prefix, int idx, std::vector<float>& out) {
                int w = 0, h = 0, n = 0;
                unsigned char* d = stbi_load((prefix + "_" + std::to_string(idx) + ".png").c_str(), &w, &h, &n, 3);
                if (!d)
                    return false;
                if (w < x1 || h < y1) { stbi_image_free(d); return false; }
                out.resize((size_t)rw * rh);
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                    {
                        const unsigned char* px = d + ((size_t)(y0 + y) * w + (x0 + x)) * 3;
                        out[(size_t)y * rw + x] = 0.299f * px[0] + 0.587f * px[1] + 0.114f * px[2];
                    }
                stbi_image_free(d);
                return true;
            };
            // Separable Gauss blur (clamped edges)
            auto blur = [&](const std::vector<float>& in, float sigma) {
                const int r = std::max(1, (int)std::ceil(3.0f * sigma));
                std::vector<float> k((size_t)2 * r + 1);
                float sum = 0.0f;
                for (int i = -r; i <= r; ++i) { k[(size_t)i + r] = std::exp(-0.5f * i * i / (sigma * sigma)); sum += k[(size_t)i + r]; }
                for (float& v : k) v /= sum;
                std::vector<float> tmp(in.size()), out(in.size());
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                    {
                        float v = 0.0f;
                        for (int i = -r; i <= r; ++i) v += k[(size_t)i + r] * in[(size_t)y * rw + std::clamp(x + i, 0, rw - 1)];
                        tmp[(size_t)y * rw + x] = v;
                    }
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                    {
                        float v = 0.0f;
                        for (int i = -r; i <= r; ++i) v += k[(size_t)i + r] * tmp[(size_t)std::clamp(y + i, 0, rh - 1) * rw + x];
                        out[(size_t)y * rw + x] = v;
                    }
                return out;
            };
            auto bandPass = [&](const std::vector<float>& in) {
                std::vector<float> fine = blur(in, 0.7f), coarse = blur(in, 1.8f);
                for (size_t i = 0; i < fine.size(); ++i) fine[i] -= coarse[i];
                return fine;
            };
            // Square morphology (radius 3)
            auto morph = [&](const std::vector<unsigned char>& in, bool dilate) {
                std::vector<unsigned char> out(in.size());
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                    {
                        unsigned char v = dilate ? 0 : 1;
                        for (int j = -3; j <= 3 && (dilate ? !v : v); ++j)
                            for (int i = -3; i <= 3; ++i)
                            {
                                const int yy = y + j, xx = x + i;
                                const unsigned char m = (yy < 0 || yy >= rh || xx < 0 || xx >= rw) ? (dilate ? 0 : 1) : in[(size_t)yy * rw + xx];
                                if (dilate && m) { v = 1; break; }
                                if (!dilate && !m) { v = 0; break; }
                            }
                        out[(size_t)y * rw + x] = v;
                    }
                return out;
            };
            double total = 0.0, worst = 1e9;
            int frames = 0, worstFrame = -1;
            for (int f = first; f <= last; ++f)
            {
                std::vector<float> ref, test;
                if (!load(a[1], f, ref) || !load(a[2], f, test))
                    continue;
                std::vector<unsigned char> mask(ref.size());
                for (size_t i = 0; i < ref.size(); ++i) mask[i] = ref[i] > 62.0f && ref[i] < 125.0f;
                mask = morph(morph(morph(mask, true), false), false);
                const std::vector<float> bs = bandPass(ref), bm = bandPass(test);
                double num = 0.0, den = 0.0;
                for (size_t i = 0; i < ref.size(); ++i)
                    if (mask[i]) { num += (double)bm[i] * bs[i]; den += (double)bs[i] * bs[i]; }
                if (den < 1.0)
                    continue;
                const double g = num / den;
                total += g;
                ++frames;
                if (g < worst) { worst = g; worstFrame = f; }
            }
            if (!frames) { err = "no frames"; return false; }
            char line[200];
            std::snprintf(line, sizeof(line), "SEQ LINE GAIN frames %d-%d (%d used): mean %.3f, worst %.3f (frame %d)", first, last, frames, total / frames, worst, worstFrame);
            Automation::Report(line);
            if (meanLimit >= 0.0f && total / frames < meanLimit) { err = std::string("mean under the limit: ") + line; return false; }
            if (worstLimit >= 0.0f && worst < worstLimit) { err = std::string("worst frame under the limit: ") + line; return false; }
            return true;
        });
        Automation::RegisterCommand("image_seq_trail", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_trail <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [max n] [diff n]"; return false; }
            // record_start opens a Recording_<time> subfolder inside the output folder
            auto frameDir = [](const std::string& dir) {
                std::error_code ec;
                std::filesystem::path best = dir;
                for (const auto& e : std::filesystem::directory_iterator(dir, ec))
                    if (e.is_directory() && e.path().filename().string().rfind("Recording_", 0) == 0 &&
                        (best == std::filesystem::path(dir) || e.path().filename() > best.filename()))
                        best = e.path();   // the newest recording (the name is a timestamp)
                return best;
            };
            const auto refDir = frameDir(a[1]), testDir = frameDir(a[2]);
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float limit = -1.0f;
            int diffLimit = 28;   // diff n: pixels deviating from the reference by this many levels are counted (a low-contrast trail, 329: the comb in the sky)
            bool edges = false;   // edges 1 (358): the reference's edge pixels (a 5x5 range of 40+) instead of the flat area: silhouette / line breakage
            for (size_t k = 9; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "diff") diffLimit = std::max(1, std::atoi(a[k + 1].c_str()));
                else if (a[k] == "edges") edges = std::atoi(a[k + 1].c_str()) != 0;
            }
            auto load = [](const std::filesystem::path& p, int& w, int& h) {
                int n = 0;
                unsigned char* d = stbi_load(p.string().c_str(), &w, &h, &n, 1);
                std::vector<int> out;
                if (d)
                {
                    out.assign(d, d + (size_t)w * h);
                    stbi_image_free(d);
                }
                return out;
            };
            double sum = 0.0;
            int worst = 0, frames = 0;
            for (int f = first; f <= last; ++f)
            {
                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06d.png", f);
                int wr = 0, hr = 0, wt = 0, ht = 0;
                const auto r = load(refDir / name, wr, hr), t = load(testDir / name, wt, ht);
                if (r.empty() || t.empty() || wr != wt || hr != ht) { err = std::string("missing or mismatched frame ") + name; return false; }
                int count = 0;
                for (int y = std::max(y0, 2); y < std::min(y1, hr - 2); ++y)
                    for (int x = std::max(x0, 2); x < std::min(x1, wr - 2); ++x)
                    {
                        int lo = 255, hi = 0;
                        for (int dy = -2; dy <= 2; ++dy)
                            for (int dx = -2; dx <= 2; ++dx)
                            {
                                const int v = r[(size_t)(y + dy) * wr + x + dx];
                                lo = std::min(lo, v);
                                hi = std::max(hi, v);
                            }
                        if ((edges ? hi - lo >= 40 : hi - lo < 16) && std::abs(t[(size_t)y * wr + x] - r[(size_t)y * wr + x]) > diffLimit)
                            ++count;
                    }
                sum += count;
                worst = std::max(worst, count);
                ++frames;
            }
            char line[160];
            std::snprintf(line, sizeof(line), "SEQ TRAIL %d frames: mean %.1f, max %d pixels off the reference in %s", frames, sum / std::max(frames, 1), worst,
                          edges ? "edges" : "flat areas");
            Automation::Report(line);
            if (limit >= 0.0f && sum / std::max(frames, 1) > limit) { err = std::string("trail over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_hatch <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [max v] (366): the excess in the test recording of the mean
        // horizontal second derivative (a vertical line / comb pattern) in the region of two recordings (record_start png fixed, the same
        // motion), the mean per frame (levels). The comb in the sky the pyramid uncovers while running sideways: 0.68 before, -0.02 after
        // the fix (relative to SSAA)
        Automation::RegisterCommand("image_seq_hatch", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_hatch <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [max v]"; return false; }
            auto frameDir = [](const std::string& dir) {
                std::error_code ec;
                std::filesystem::path best = dir;
                for (const auto& e : std::filesystem::directory_iterator(dir, ec))
                    if (e.is_directory() && e.path().filename().string().rfind("Recording_", 0) == 0 &&
                        (best == std::filesystem::path(dir) || e.path().filename() > best.filename()))
                        best = e.path();
                return best;
            };
            const auto refDir = frameDir(a[1]), testDir = frameDir(a[2]);
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float limit = -1.0f;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
            auto load = [](const std::filesystem::path& p, int& w, int& h) {
                int n = 0;
                unsigned char* d = stbi_load(p.string().c_str(), &w, &h, &n, 1);
                std::vector<int> out;
                if (d)
                {
                    out.assign(d, d + (size_t)w * h);
                    stbi_image_free(d);
                }
                return out;
            };
            auto energy = [&](const std::vector<int>& img, int w, int h) {
                double sum = 0.0;
                int count = 0;
                for (int y = std::max(y0, 0); y < std::min(y1, h); ++y)
                    for (int x = std::max(x0, 1); x < std::min(x1, w - 1); ++x)
                    {
                        const size_t i = (size_t)y * w + x;
                        sum += std::abs(img[i + 1] - 2 * img[i] + img[i - 1]);
                        ++count;
                    }
                return count ? sum / count : 0.0;
            };
            double total = 0.0, worst = -1e9;
            int frames = 0;
            for (int f = first; f <= last; ++f)
            {
                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06d.png", f);
                int wr = 0, hr = 0, wt = 0, ht = 0;
                const auto r = load(refDir / name, wr, hr), t = load(testDir / name, wt, ht);
                if (r.empty() || t.empty() || wr != wt || hr != ht) { err = std::string("missing or mismatched frame ") + name; return false; }
                const double e = energy(t, wt, ht) - energy(r, wr, hr);
                total += e;
                worst = std::max(worst, e);
                ++frames;
            }
            const double mean = total / std::max(frames, 1);
            char line[160];
            std::snprintf(line, sizeof(line), "SEQ HATCH %d frames: mean %.3f, max %.3f (horizontal 2nd derivative over the reference)", frames, mean, worst);
            Automation::Report(line);
            if (limit >= 0.0f && mean > limit) { err = std::string("hatch over the limit: ") + line; return false; }
            return true;
        });
        // image_seq_dots <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [level n] [sky s] [max v] (336): in the region of two recordings
        // (record_start png fixed, the same motion), the number of single pixels darker by n levels (default 8) than both horizontal
        // neighbours, the excess in the test recording per frame. sky s: only places where all 5 horizontal pixels in the reference are
        // brighter than s (sky); the lines of textured surfaces do not count. The dotted dark line staying 1-3 pixels beside the pyramid's
        // silhouette while walking sideways (the history of a receding edge): native TAA 7.1 -> 1.6
        Automation::RegisterCommand("image_seq_dots", [](const Args& a, std::string& err) {
            if (a.size() < 9) { err = "image_seq_dots <ref dir> <test dir> <first> <last> x0 y0 x1 y1 [level n] [sky s] [max v]"; return false; }
            auto frameDir = [](const std::string& dir) {
                std::error_code ec;
                std::filesystem::path best = dir;
                for (const auto& e : std::filesystem::directory_iterator(dir, ec))
                    if (e.is_directory() && e.path().filename().string().rfind("Recording_", 0) == 0 &&
                        (best == std::filesystem::path(dir) || e.path().filename() > best.filename()))
                        best = e.path();
                return best;
            };
            const auto refDir = frameDir(a[1]), testDir = frameDir(a[2]);
            const int first = std::atoi(a[3].c_str()), last = std::atoi(a[4].c_str());
            const int x0 = std::atoi(a[5].c_str()), y0 = std::atoi(a[6].c_str()), x1 = std::atoi(a[7].c_str()), y1 = std::atoi(a[8].c_str());
            float limit = -1.0f;
            int level = 8, sky = -1;
            for (size_t k = 9; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max") limit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "level") level = std::atoi(a[k + 1].c_str());
                else if (a[k] == "sky") sky = std::atoi(a[k + 1].c_str());
            }
            auto load = [](const std::filesystem::path& p, int& w, int& h) {
                int n = 0;
                unsigned char* d = stbi_load(p.string().c_str(), &w, &h, &n, 1);
                std::vector<int> out;
                if (d)
                {
                    out.assign(d, d + (size_t)w * h);
                    stbi_image_free(d);
                }
                return out;
            };
            auto dots = [&](const std::vector<int>& img, const std::vector<int>& ref, int w, int h) {
                int count = 0;
                for (int y = std::max(y0, 0); y < std::min(y1, h); ++y)
                    for (int x = std::max(x0, 2); x < std::min(x1, w - 2); ++x)
                    {
                        const size_t i = (size_t)y * w + x;
                        if (sky >= 0 && std::min({ ref[i - 2], ref[i - 1], ref[i], ref[i + 1], ref[i + 2] }) <= sky)
                            continue;
                        if (std::min(img[i - 1], img[i + 1]) - img[i] > level)
                            ++count;
                    }
                return count;
            };
            double total = 0.0;
            int frames = 0, worst = -1 << 30;
            for (int f = first; f <= last; ++f)
            {
                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06d.png", f);
                int wr = 0, hr = 0, wt = 0, ht = 0;
                const auto r = load(refDir / name, wr, hr), t = load(testDir / name, wt, ht);
                if (r.empty() || t.empty() || wr != wt || hr != ht) { err = std::string("missing or mismatched frame ") + name; return false; }
                const int e = dots(t, r, wt, ht) - dots(r, r, wr, hr);
                total += e;
                worst = std::max(worst, e);
                ++frames;
            }
            const double mean = total / std::max(frames, 1);
            char line[160];
            std::snprintf(line, sizeof(line), "SEQ DOTS %d frames: mean %.3f, max %d pixels darker than both horizontal neighbours by %d+ (over the reference)",
                          frames, mean, worst, level);
            Automation::Report(line);
            if (limit >= 0.0f && mean > limit) { err = std::string("dots over the limit: ") + line; return false; }
            return true;
        });
        // render_setting <name> <value>: an image setting of the active scene (the RenderSettingSet names in scripts:
        // Post.AOIntensity ...). So the tests can run with settings other than the template's defaults (as in the user's project)
        Automation::RegisterCommand("render_setting", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ActiveScene) { err = "render_setting <name> <value>"; return false; }
            if (!CQS::SetRenderSettingFromText(*m_ActiveScene, a[1], a[2])) { err = "unknown setting or value: " + a[1]; return false; }
            return true;
        });
        // fixed_step <fps> (0: off): the game advances exactly 1 / fps seconds every frame (the time of a fixed-step recording, without
        // recording). While the preparation frames before the recording (Play, the player settling) ran in real time the player's motion
        // changed slightly from run to run (0.2 pixels on frame 160 of walking sideways); so the recordings of the old / new build can be
        // compared pixel by pixel. record_stop turns it off
        Automation::RegisterCommand("fixed_step", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "fixed_step <fps> (0: off)"; return false; }
            const float fps = (float)std::atof(a[1].c_str());
            TimeManager::SetCaptureDeltaTime(fps > 0.0f ? 1.0f / fps : 0.0f);
            return true;
        });
        // random_seed <n>: seeds the shared random number generator of the scripts and the engine (RandomRange, Random::Float). Scenes
        // with randomness (the muzzle flash's rotation / size, smoke) give the same frames in two runs; the old / new build can be
        // compared frame by frame
        Automation::RegisterCommand("random_seed", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "random_seed <n>"; return false; }
            Math::Random::SetSeed((uint32_t)std::stoul(a[1]));
            return true;
        });
        // time_set <seconds>: sets the engine time (TimeManager::GetTime: water waves, shader time). Water animates with the time since the
        // editor started, so an SSAA recording and a TAA + NIS recording of the same run saw different waves; with time_set before each
        // recording (and fixed_step) both see the same wave phase frame by frame
        Automation::RegisterCommand("time_set", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "time_set <seconds>"; return false; }
            TimeManager::SetTime((float)std::atof(a[1].c_str()));
            return true;
        });
        // image_diff <a.png> <b.png> u0 v0 u1 v1 [max% p] [diff n]: the share of pixels differing by more than n levels in the region
        // (0..1) of two screenshots (screenshot / screenshot_frames). Is the first shown frame of Play the same as the following ones
        // (345: what the window shows, not the Game view's framebuffer; the game's first frame is drawn before the tab comes to the front)
        Automation::RegisterCommand("image_diff", [](const Args& a, std::string& err) {
            if (a.size() < 7) { err = "image_diff <a.png> <b.png> u0 v0 u1 v1 [max% p] [min% p] [diff n]"; return false; }
            float limit = -1.0f, minLimit = -1.0f;   // min%: must differ at least this much (that something really changed)
            int diffLimit = 8;
            for (size_t k = 7; k + 1 < a.size(); k += 2)
            {
                if (a[k] == "max%") limit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "min%") minLimit = (float)std::atof(a[k + 1].c_str());
                else if (a[k] == "diff") diffLimit = std::max(1, std::atoi(a[k + 1].c_str()));
            }
            int wa = 0, ha = 0, wb = 0, hb = 0, n = 0;
            unsigned char* da = stbi_load(a[1].c_str(), &wa, &ha, &n, 3);
            unsigned char* db = stbi_load(a[2].c_str(), &wb, &hb, &n, 3);
            if (!da || !db || wa != wb || ha != hb)
            {
                if (da) stbi_image_free(da);
                if (db) stbi_image_free(db);
                err = "missing or mismatched image";
                return false;
            }
            auto toPx = [](const std::string& v, int size) { return std::clamp((int)(std::stof(v) * (float)size), 0, size); };
            const int x0 = toPx(a[3], wa), y0 = toPx(a[4], ha), x1 = toPx(a[5], wa), y1 = toPx(a[6], ha);
            long long count = 0, total = 0;
            for (int y = std::min(y0, y1); y < std::max(y0, y1); ++y)
                for (int x = std::min(x0, x1); x < std::max(x0, x1); ++x)
                {
                    const size_t i = ((size_t)y * wa + x) * 3;
                    int d = 0;
                    for (int c = 0; c < 3; ++c)
                        d = std::max(d, std::abs((int)da[i + c] - (int)db[i + c]));
                    count += d > diffLimit ? 1 : 0;
                    ++total;
                }
            stbi_image_free(da);
            stbi_image_free(db);
            const float pct = total ? 100.0f * (float)count / (float)total : 0.0f;
            char line[160];
            std::snprintf(line, sizeof(line), "IMAGE DIFF %.3f%% of %lld pixels differ by more than %d levels", pct, total, diffLimit);
            Automation::Report(line);
            if (limit >= 0.0f && pct > limit) { err = std::string("difference over the limit: ") + line; return false; }
            if (minLimit >= 0.0f && pct < minLimit) { err = std::string("difference under the minimum: ") + line; return false; }
            return true;
        });
        // game_velocity_marks <frames> [max% p]: the largest share over the next N frames of pixels marked as "the object's old place"
        // (w = 2, a background with no velocity written) in the Game view's motion vector texture. TAA / TAAU drop the history on these
        // pixels (334: while jumping the old place of the camera-attached arms marked an area close to half the screen)
        Automation::RegisterCommand("game_velocity_marks", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_GamePanel) { err = "game_velocity_marks <frames> [max% p]"; return false; }
            const int frames = std::max(1, std::atoi(a[1].c_str()));
            float maxPercent = -1.0f;
            for (size_t k = 2; k + 1 < a.size(); k += 2)
                if (a[k] == "max%") maxPercent = std::stof(a[k + 1]);
            auto worst = std::make_shared<double>(0.0);
            auto seen = std::make_shared<int>(0);
            Automation::AddFrameCheck("game velocity marks", frames, [this, worst, seen, frames, maxPercent](uint32_t, uint32_t, std::string& e) {
                PostProcessStack& st = m_GamePanel->GetPostProcessStack();
                const uint32_t tex = st.GetObjectVelocityTexture();
                const int w = (int)st.GetWidth(), h = (int)st.GetHeight();
                double pct = 0.0;
                if (tex && w > 0 && h > 0)
                {
                    std::vector<float> px((size_t)w * h * 4);
                    glGetTextureImage(tex, 0, GL_RGBA, GL_FLOAT, (GLsizei)(px.size() * sizeof(float)), px.data());
                    size_t marked = 0;
                    for (size_t i = 0; i < (size_t)w * h; ++i)
                        marked += (px[i * 4 + 3] > 1.5f && px[i * 4 + 3] < 2.5f && px[i * 4] >= 5000.0f) ? 1 : 0;
                    pct = 100.0 * (double)marked / ((double)w * h);
                }
                *worst = std::max(*worst, pct);
                if (++*seen < frames)
                    return true;
                char line[160];
                std::snprintf(line, sizeof(line), "VELOCITY MARKS %d frames: at most %.3f%% of the Game view marked as an object's old place", frames, *worst);
                Automation::Report(line);
                if (maxPercent >= 0.0f && *worst > maxPercent) { e = std::string("over the limit: ") + line; return false; }
                return true;
            });
            return true;
        });
        Automation::RegisterCommand("game_region_change", [this](const Args& a, std::string& err) {
            static std::vector<uint8_t> s_Marked;
            static int s_W = 0, s_H = 0;
            if (a.size() < 6 || !m_GamePanel || !m_GamePanel->GetFramebuffer()) { err = "game_region_change mark|expect u0 v0 u1 v1 [cond]"; return false; }
            const auto& fb = m_GamePanel->GetFramebuffer();
            const auto& spec = fb->GetSpecification();
            auto toPx = [](const std::string& v, uint32_t size) { return std::clamp((int)(std::stof(v) * (float)size), 0, (int)size - 1); };
            const int x0 = toPx(a[2], spec.Width), y0 = toPx(a[3], spec.Height), x1 = toPx(a[4], spec.Width), y1 = toPx(a[5], spec.Height);
            const int w = std::max(1, std::abs(x1 - x0) + 1), h = std::max(1, std::abs(y1 - y0) + 1);
            std::vector<uint8_t> px((size_t)w * h * 4);
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, std::min(x0, x1), std::min(y0, y1), 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                                 (GLsizei)px.size(), px.data());
            if (a[1] == "mark")
            {
                s_Marked = std::move(px);
                s_W = w;
                s_H = h;
                return true;
            }
            if (a[1] != "expect" || a.size() < 7) { err = "game_region_change mark|expect u0 v0 u1 v1 [cond]"; return false; }
            if (w != s_W || h != s_H || s_Marked.size() != px.size()) { err = "region differs from the marked one"; return false; }
            double sum = 0.0;
            int over20 = 0, peak = 0;
            for (size_t i = 0; i < px.size(); i += 4)
            {
                int d = 0;
                for (int c = 0; c < 3; ++c)
                {
                    const int dc = std::abs((int)px[i + c] - (int)s_Marked[i + c]);
                    sum += dc;
                    d = std::max(d, dc);
                }
                over20 += d > 20 ? 1 : 0;
                peak = std::max(peak, d);
            }
            const float have = (float)(sum / (3.0 * (double)w * h));
            Automation::Report("REGION_CHANGE " + std::to_string(have) + " pixels>20 " + std::to_string(over20) + " max " + std::to_string(peak));
            const std::string& cond = a[6];
            bool ok;
            if (cond[0] == '>') ok = have > std::stof(cond.substr(1));
            else if (cond[0] == '<') ok = have < std::stof(cond.substr(1));
            else ok = std::abs(have - std::stof(cond)) <= 0.5f;
            if (!ok) err = "change " + std::to_string(have);
            return ok;
        });
        // viewport_region_change mark|expect <u0 v0 u1 v1> [<v | >v | <last+v | <last*v]: the Viewport counterpart of game_region_change
        // (a trail / residue check in the scene view, 287). "<last+v" / "<last*v": at most v more than / less than v times the change the
        // previous expect measured (comparing the same motion with two settings, e.g. Screen UI off / on)
        Automation::RegisterCommand("viewport_region_change", [this](const Args& a, std::string& err) {
            static std::vector<uint8_t> s_Marked;
            static int s_W = 0, s_H = 0;
            static float s_LastChange = -1.0f;
            if (a.size() < 6 || !m_ViewportPanel || !m_ViewportPanel->GetFramebuffer()) { err = "viewport_region_change mark|expect u0 v0 u1 v1 [cond]"; return false; }
            const auto& fb = m_ViewportPanel->GetFramebuffer();
            const auto& spec = fb->GetSpecification();
            auto toPx = [](const std::string& v, uint32_t size) { return std::clamp((int)(std::stof(v) * (float)size), 0, (int)size - 1); };
            const int x0 = toPx(a[2], spec.Width), y0 = toPx(a[3], spec.Height), x1 = toPx(a[4], spec.Width), y1 = toPx(a[5], spec.Height);
            const int w = std::max(1, std::abs(x1 - x0) + 1), h = std::max(1, std::abs(y1 - y0) + 1);
            std::vector<uint8_t> px((size_t)w * h * 4);
            glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, std::min(x0, x1), std::min(y0, y1), 0, w, h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                                 (GLsizei)px.size(), px.data());
            if (a[1] == "mark")
            {
                s_Marked = std::move(px);
                s_W = w;
                s_H = h;
                return true;
            }
            if (a[1] != "expect" || a.size() < 7) { err = "viewport_region_change mark|expect u0 v0 u1 v1 [cond]"; return false; }
            if (w != s_W || h != s_H || s_Marked.size() != px.size()) { err = "region differs from the marked one"; return false; }
            double sum = 0.0;
            int over20 = 0, peak = 0, darker20 = 0;
            for (size_t i = 0; i < px.size(); i += 4)
            {
                int d = 0;
                for (int c = 0; c < 3; ++c)
                {
                    const int dc = std::abs((int)px[i + c] - (int)s_Marked[i + c]);
                    sum += dc;
                    d = std::max(d, dc);
                }
                over20 += d > 20 ? 1 : 0;
                peak = std::max(peak, d);
                // A pixel that was more than 20 levels darker at the marked moment than now: a dark residue a deleted object left (shadow /
                // AO, 291); the re-accumulation of an opened area changes in both directions, so it affects this count little
                const int lumNow = (int)px[i] * 54 + (int)px[i + 1] * 183 + (int)px[i + 2] * 19;
                const int lumMarked = (int)s_Marked[i] * 54 + (int)s_Marked[i + 1] * 183 + (int)s_Marked[i + 2] * 19;
                darker20 += (lumNow - lumMarked) > 20 * 256 ? 1 : 0;
            }
            const float have = (float)(sum / (3.0 * (double)w * h));
            Automation::Report("REGION_CHANGE " + std::to_string(have) + " pixels>20 " + std::to_string(over20) + " darker-at-mark>20 " + std::to_string(darker20) +
                               " max " + std::to_string(peak));
            const std::string& cond = a[6];
            bool ok;
            if (cond.rfind("<last+", 0) == 0 || cond.rfind("<last*", 0) == 0)
            {
                if (s_LastChange < 0.0f) { err = "no earlier viewport_region_change expect to compare with"; return false; }
                const float v = std::stof(cond.substr(6));
                const float limit = cond[5] == '*' ? s_LastChange * v : s_LastChange + v;
                ok = have < limit;
                if (!ok) err = "change " + std::to_string(have) + " (earlier " + std::to_string(s_LastChange) + ", limit " + std::to_string(limit) + ")";
            }
            else if (cond.rfind("px20<", 0) == 0)
            {
                // px20<N: the number of pixels changing by more than 20 levels is less than N (a thin line trail: it gets lost in the mean
                // jitter noise, 291 / 292)
                ok = over20 < std::stoi(cond.substr(5));
                if (!ok) err = std::to_string(over20) + " pixels changed by more than 20 levels";
            }
            else if (cond.rfind("dark20<", 0) == 0)
            {
                // dark20<N: the number of pixels that were more than 20 levels darker at the marked moment than now is less than N (the dark
                // residue of a deleted object, 291)
                ok = darker20 < std::stoi(cond.substr(7));
                if (!ok) err = std::to_string(darker20) + " pixels were more than 20 levels darker at the mark";
            }
            else
            {
                if (cond[0] == '>') ok = have > std::stof(cond.substr(1));
                else if (cond[0] == '<') ok = have < std::stof(cond.substr(1));
                else ok = std::abs(have - std::stof(cond)) <= 0.5f;
                if (!ok) err = "change " + std::to_string(have);
            }
            s_LastChange = have;
            return ok;
        });
        Automation::RegisterCommand("gpu", [this](const Args& a, std::string& err) {
            // gpu expect_backend <api> | gpu simulate <preset|off> | gpu expect_aa|expect_upscaler <name> available|unavailable [reason text] |
            // gpu self_test [file] | gpu self_test_done | gpu expect_report <method> <PASS|FAIL|FALLBACK|UNAVAILABLE> | gpu report_has_no <status> |
            // gpu compile_all_shaders [direct3d11] | gpu expect_shaders_ok | gpu expect_shader_math
            auto norm = [](std::string v) {
                std::string out;
                for (char c : v)
                    if (c != ' ' && c != '_')
                        out += (char)std::tolower((unsigned char)c);
                return out;
            };
            if (a.size() < 2) { err = "gpu simulate|expect_aa|expect_upscaler|self_test|self_test_done|expect_report|report_has_no|lost_frame ..."; return false; }
            const std::string sub = a[1];
            if (sub == "lost_frame")
            {
                LostFrames::Note();   // gpu lost_frame: as if the graphics card had not finished a frame
                return true;
            }
            if (sub == "perf_experiments")
            {
                StartPerformanceExperiments();   // gpu perf_experiments: the same as Debug > Performance Experiments
                return true;
            }
            if (sub == "perf_report")
            {
                // gpu perf_report: the same as Debug > Performance Report; "gpu expect_perf_report" checks the file after enough frames
                StartPerformanceReport();
                return true;
            }
            if (sub == "expect_perf_experiments")
            {
                const std::filesystem::path path = (Project::GetActive() ? Project::GetActiveProjectDirectory() : std::filesystem::current_path()) / "PerformanceExperiments.txt";
                std::ifstream in(path);
                std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                int steps = 0;
                for (size_t at = 0; (at = text.find(" GPU ", at)) != std::string::npos; at += 5)
                    ++steps;
                Automation::Report("Performance experiments: " + std::to_string(steps) + " steps");
                if (steps < kPerfExperimentCount || text.find("baseline") == std::string::npos)
                {
                    err = "PerformanceExperiments.txt: " + std::to_string(steps) + " steps";
                    return false;
                }
                return true;
            }
            if (sub == "expect_perf_report")
            {
                // The report of the first user run had 0 frames (a minimized window, GPU times that never resolved): it must have recorded rendered frames,
                // an average, the slowest frame and a table of GPU passes
                const std::filesystem::path path = (Project::GetActive() ? Project::GetActiveProjectDirectory() : std::filesystem::current_path()) / "PerformanceReport.txt";
                std::ifstream in(path);
                std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                int frames = -1;
                if (const size_t at = text.find("Frames recorded: "); at != std::string::npos)
                    frames = std::atoi(text.c_str() + at + 17);
                const bool slowest = text.find("Slowest frame (CPU)") != std::string::npos;
                const size_t gpuAt = text.find("GPU passes");
                const bool passRows = gpuAt != std::string::npos && text.find('\t', gpuAt) != std::string::npos;
                if (text.find("Median CPU frame: ") == std::string::npos || text.find("(median ", gpuAt) == std::string::npos || text.find("Slowest frames (") == std::string::npos)
                {
                    err = "PerformanceReport.txt: the medians or the slowest frames are missing";
                    return false;
                }
                Automation::Report("Performance report: " + std::to_string(frames) + " frames, slowest frame line " + (slowest ? "yes" : "no") + ", GPU pass rows " + (passRows ? "yes" : "no"));
                // gpu expect_perf_report [min frames]: the report stops after 45 s; a slow device (the FPS template on the Windows probe's software device,
                // ~3 FPS) records fewer than the default 200 frames in that time
                const int minFrames = a.size() > 2 ? std::max(1, std::atoi(a[2].c_str())) : 200;
                // Direct3D 11: what is already bound is not set again (it was about 9 binding calls for every draw)
                if (const size_t at = text.find("Per frame: "); at != std::string::npos)
                {
                    const double draws = std::atof(text.c_str() + at + 11);
                    const size_t bindAt = text.find("draw calls, ", at);
                    const double binds = bindAt != std::string::npos ? std::atof(text.c_str() + bindAt + 12) : 1e9;
                    Automation::Report("Direct3D 11 per frame: " + std::to_string(draws) + " draws, " + std::to_string(binds) + " binding calls");
                    if (draws > 200.0 && binds > draws * 3.0)
                    {
                        err = "too many binding calls: " + std::to_string(binds) + " for " + std::to_string(draws) + " draws";
                        return false;
                    }
                }
                if (frames < minFrames || !slowest || !passRows)
                {
                    err = "PerformanceReport.txt: " + std::to_string(frames) + " frames, slowest frame " + (slowest ? "yes" : "no") + ", GPU pass rows " + (passRows ? "yes" : "no");
                    return false;
                }
                return true;
            }
            if (sub == "dx_shader_report")
            {
                // gpu dx_shader_report: every pixel shader the Direct3D translation layer compiled so far (temporary registers, dynamic flow
                // control, instructions, indexable temporary arrays), one line each; nothing on other back ends
                const auto all = GLEmu::GetAllPixelShaderStats();
                for (const auto& [label, st] : all)
                    Automation::Report("DX SHADER " + label + ": " + std::to_string(st.TempRegisters) + " temps, " + std::to_string(st.DynamicFlowControl) + " flow, " +
                                       std::to_string(st.Instructions) + " instructions, " + std::to_string(st.TempArrays) + " array registers");
                Automation::Report("DX SHADERS recorded: " + std::to_string(all.size()));
                return true;
            }
            if (sub == "expect_dx_shader" && a.size() > 2)
            {
                // gpu expect_dx_shader <shader> [max_temps <n>] [min_flow <n>] [max_arrays <n>]: on the Direct3D translation layers, the pixel shader of
                // the named program as the HLSL compiler built it (Liste 4: the TAA programs keep their branches, so an Intel GPU does not run out of
                // registers; max_arrays: indexable temporary arrays, which AMD keeps in scratch memory); on other back ends nothing is recorded and
                // the check passes
                const GLEmu::PixelShaderStats st = GLEmu::GetPixelShaderStats(a[2]);
                if (st.TempRegisters < 0)
                {
                    Automation::Report("DX SHADER " + a[2] + ": not recorded (not a Direct3D translation layer)");
                    return true;
                }
                Automation::Report("DX SHADER " + a[2] + ": " + std::to_string(st.TempRegisters) + " temporary registers, " + std::to_string(st.DynamicFlowControl) +
                                   " dynamic flow control, " + std::to_string(st.Instructions) + " instructions, " + std::to_string(st.TempArrays) +
                                   " indexable temporary arrays");
                for (size_t i = 3; i + 1 < a.size(); i += 2)
                {
                    const int v = std::atoi(a[i + 1].c_str());
                    if (a[i] == "max_temps" && st.TempRegisters > v) { err = a[2] + ": " + std::to_string(st.TempRegisters) + " temporary registers > " + a[i + 1]; return false; }
                    if (a[i] == "min_flow" && st.DynamicFlowControl < v) { err = a[2] + ": " + std::to_string(st.DynamicFlowControl) + " dynamic flow control < " + a[i + 1]; return false; }
                    if (a[i] == "max_arrays" && st.TempArrays > v) { err = a[2] + ": " + std::to_string(st.TempArrays) + " indexable temporary arrays > " + a[i + 1]; return false; }
                }
                return true;
            }
            if (sub == "expect_no_unimplemented")
            {
                // 323: no unimplemented GL function was called in the translation layer (Vulkan / Direct3D / Metal / WebGPU) (glObjectLabel
                // warned on every start); the counter is always 0 on OpenGL
                const int n = GLEmu::UnimplementedCallCount();
                Automation::Report("UNIMPLEMENTED GL calls: " + std::to_string(n) + (n ? " (" + GLEmu::UnimplementedCallNames() + ")" : std::string()));
                if (n) { err = "unimplemented GL functions called: " + GLEmu::UnimplementedCallNames(); return false; }
                return true;
            }
            if (sub == "compile_all_shaders")
            {
                // gpu compile_all_shaders: every .cqsh of Engine/src/Shaders is compiled and linked on this back end (not only the ones the editor
                // loads at start); failures are recorded for "gpu expect_shaders_ok" (a shader that links on one back end and not on another, like the
                // TAA shaders on Direct3D 11 in 0.58.0, is found before a release). direct3d11: do they also stay within Direct3D 11's registers (on any back end)?
                const bool direct3D11 = a.size() > 2 && a[2] == "direct3d11";
                int fit = 0;
                std::string tooMuch, unknown;
                std::vector<std::string> files;
                std::error_code ec;
                for (const auto& entry : std::filesystem::recursive_directory_iterator("Engine/src/Shaders", ec))
                    if (entry.is_regular_file() && entry.path().extension() == ".cqsh" &&
                        entry.path().generic_string().find("/Forward/Standard.cqsh") == std::string::npos)   // gets the frame uniform block from the material system: alone it does not link on any back end
                        files.push_back(entry.path().generic_string());
                std::sort(files.begin(), files.end());
                if (files.empty()) { err = "no shaders found under Engine/src/Shaders"; return false; }
                if (direct3D11)
                {
                    // A program compiled with OpenGL's rules first, as after a start with an empty shader cache: the translation for Direct3D must not depend on the order
                    std::map<ShaderStage, std::vector<uint32_t>> spirv;
                    std::string log;
                    if (!ShaderCompiler::CompileToSPIRV({ { ShaderStage::Vertex, "#version 450 core\nvoid main() { gl_Position = vec4(float(gl_VertexID)); }\n" } }, "order", spirv, log))
                    { err = "the first program could not be compiled: " + log; return false; }
                }
                for (const auto& f : files)
                {
                    auto shader = Shader::Create(f);
                    if (shader)
                        (void)shader->IsValid();   // shaders compile on first use: this is the use
                    if (!shader || !direct3D11)
                        continue;
                    // The text the graphics API receives: the cross-compiled GLSL (array sizes are plain numbers there, unused textures are gone)
                    const auto sent = [&](ShaderStage stage)
                    {
                        const std::string cross = shader->GetStageCode((int)stage, "glsl");
                        return cross.find("#version") != std::string::npos ? cross : shader->GetStageCode((int)stage, "source");
                    };
                    const std::string vertex = sent(ShaderStage::Vertex), fragment = sent(ShaderStage::Fragment);
                    std::string log;
                    if (vertex.empty() || fragment.empty())
                        continue;
                    if (GLEmu::FitsDirect3D11(vertex, fragment, log))
                    {
                        ++fit;
                        continue;
                    }
                    Automation::Report("DIRECT3D 11: " + f + ": " + log);
                    std::string& list = log.find(" exceeds ") != std::string::npos ? tooMuch : unknown;
                    list += (list.empty() ? "" : ", ") + std::filesystem::path(f).stem().string();
                }
                Automation::Report("COMPILED " + std::to_string(files.size()) + " shaders" + (direct3D11 ? ", " + std::to_string(fit) + " fit Direct3D 11" : ""));
                if (!tooMuch.empty()) { err = "too many registers for Direct3D 11: " + tooMuch; return false; }
                if (!unknown.empty()) { err = "could not be translated for Direct3D 11: " + unknown; return false; }
                if (direct3D11 && !fit) { err = "no shader could be checked"; return false; }
                return true;
            }
            if (sub == "expect_shader_math")
            {
                // gpu expect_shader_math: isnan() and isinf() of a shader answer right with this graphics API (ShaderMathCheck.h)
                const std::string wrong = CheckShaderMath();
                Automation::Report("SHADER MATH " + (wrong.empty() ? std::string("right") : wrong));
                if (!wrong.empty()) { err = "wrong answers in a shader: " + wrong; return false; }
                return true;
            }
            if (sub == "expect_shaders_ok")
            {
                // Were all the draw shaders linked on this back end (except the back end's known gaps: compute shaders, multisampled
                // textures). On Metal PBR / Terrain exceeded the 16-sampler limit and only the sky was drawn
                std::string bad;
                // Compute shaders now link in the translation layers too (307): an error is expected only if the layer does not report
                // compute or an image atomic is needed and missing (Metal, a GPU without texture atomics)
                const auto& caps = AntiAliasing::GetCaps();
                for (const auto& [name, reason] : GetShaderFailures())
                {
                    const bool computeMissing = !caps.Compute && (reason.find("compute") != std::string::npos || reason.find("Compute") != std::string::npos);
                    const bool atomicsMissing = !caps.ImageAtomics && reason.find("image atomics") != std::string::npos;
                    const bool known = reason.find("Only vertex") != std::string::npos ||
                                       reason.find("sampler2DMS") != std::string::npos || reason.find("Multisample textures") != std::string::npos ||
                                       reason.find("desktop GLSL") != std::string::npos ||   // GBAA's geometry shader: not on OpenGL ES (the mode falls back to SMAA)
                                       computeMissing || atomicsMissing;
                    Automation::Report(std::string("SHADER ") + (known ? "unsupported here: " : "FAILED: ") + name + " (" + reason.substr(0, 160) + ")");
                    if (!known)
                        bad += (bad.empty() ? "" : ", ") + name;
                }
                if (!bad.empty()) { err = "shaders failed: " + bad; return false; }
                return true;
            }
            if (sub == "expect_dlss_rtx")
            {
                // The rule on a simulated RTX: selectable if the DLSS plug-in was compiled, grey with the reason "no
                // plug-in" if not
                const AntiAliasing::Availability av = AntiAliasing::GetUpscalerAvailability(UpscalerMode::DLSS);
                Automation::Report(std::string("DLSS on simulated RTX: ") + (av.Available ? "available" : av.Reason));
                const bool ok = DLSSUpscaler::IsCompiled() ? av.Available
                                                           : (!av.Available && std::string(av.Reason).find("optional NVIDIA DLSS plugin") != std::string::npos);
                if (!ok) err = av.Available ? "available without the plugin" : std::string("reason is: ") + av.Reason;
                return ok;
            }
            if (sub == "dlss_probe")
            {
                // gpu dlss_probe [expect text]: tries to start NGX directly, skipping the vendor check (on a non-NVIDIA card it must give
                // the reason without crashing; on RTX it says DLSS is really usable)
                std::string reason;
                const bool available = DLSSUpscaler::IsAvailable(reason);
                Automation::Report(std::string("DLSS ") + (DLSSUpscaler::IsCompiled() ? "plugin built, " : "plugin not built, ") +
                                   (available ? "available" : "not available: " + reason));
                std::string text;
                for (size_t i = 2; i < a.size(); ++i)
                    text += (text.empty() ? "" : " ") + a[i];
                if (!text.empty() && reason.find(text) == std::string::npos && !available) { err = "reason is: " + reason; return false; }
                return true;
            }
            if (sub == "interop_test")
            {
                // gpu interop_test: does OpenGL <-> Vulkan image sharing (the DLSS / XeSS bridge) work end to end on this GPU
#ifdef CQ_VULKAN_ENABLED
                std::string report;
                const bool ok = VkGLInterop::SelfTest(report);
                Automation::Report("INTEROP " + report);
                if (!ok) err = report;
                return ok;
#else
                err = "Vulkan is not part of this build";
                return false;
#endif
            }
            if (sub == "expect_gl" && a.size() > 2)
            {
                // gpu expect_gl <4.6|4.5|4.1|3.3|es3.2|es3.1|es3.0|webgl2>: does the OpenGL back end run with the requested profile (37: --gl /
                // CQ_GL_PROFILE); even if the driver gives a higher version, the shader target, the DSA emulation and the compute rule must be that
                // profile's
                GLProfile::Kind kind;
                if (!GLProfile::Parse(a[2], kind) || kind == GLProfile::Kind::Auto) { err = "unknown profile " + a[2]; return false; }
                const auto& prof = GLProfile::Current();
                struct Want { bool ES; int GLSL; bool DSA; bool Compute; };
                Want want{};
                switch (kind)
                {
                    case GLProfile::Kind::GL46: case GLProfile::Kind::GL45: want = { false, 450, true, true }; break;
                    case GLProfile::Kind::GL41: want = { false, 410, false, false }; break;
                    case GLProfile::Kind::GL33: want = { false, 330, false, false }; break;
                    case GLProfile::Kind::GLES32: want = { true, 320, false, true }; break;
                    case GLProfile::Kind::GLES31: want = { true, 310, false, true }; break;
                    default: want = { true, 300, false, false }; break;
                }
                const bool compute = AntiAliasing::GetRealCaps().Compute;
                Automation::Report("GL " + prof.Description + " | requested " + GLProfile::KindName(GLProfile::GetRequested()) + " | effective " +
                                   std::to_string(prof.Major) + "." + std::to_string(prof.Minor) + " | GLSL " + std::to_string(prof.GLSLVersion) +
                                   (prof.GLSLES ? " es" : "") + (prof.HasDSA ? "" : " | DSA emulated") + " | compute " + (compute ? "yes" : "no"));
                if (RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL) { err = "backend is " + std::string(RendererAPI::GetBackendName()); return false; }
                if (GLProfile::GetRequested() != kind) { err = std::string("requested profile is ") + GLProfile::KindName(GLProfile::GetRequested()); return false; }
                if (prof.ES != want.ES || prof.GLSLES != want.ES || prof.GLSLVersion != want.GLSL || prof.HasDSA != want.DSA || compute != want.Compute)
                {
                    err = "profile does not match " + a[2];
                    return false;
                }
                return true;
            }
            if (sub == "expect_backend" && a.size() > 2)
            {
                // gpu expect_backend <OpenGL|Vulkan|Metal|...>: that the editor really draws with that graphics API (CI: Metal on
                // macOS)
                const std::string have = RendererAPI::GetBackendName();
                Automation::Report("BACKEND " + have + " | " + AntiAliasing::GetRealCaps().Renderer);
                if (norm(have) != norm(a[2])) { err = "backend is " + have; return false; }
                return true;
            }
            if (sub == "simulate" && a.size() > 2)
            {
                if (!AntiAliasing::SetSimulatedGPU(a[2])) { err = "unknown preset " + a[2]; return false; }
                return true;
            }
            if ((sub == "expect_aa" || sub == "expect_upscaler") && a.size() > 3)
            {
                AntiAliasing::Availability av;
                bool found = false;
                if (sub == "expect_aa")
                {
                    for (int i = 0; i < AntiAliasing::GetModeCount() && !found; ++i)
                        if (norm(AntiAliasing::GetInfo((AntiAliasingMode)i).Name) == norm(a[2]))
                            av = AntiAliasing::GetAvailability((AntiAliasingMode)i), found = true;
                }
                else
                {
                    for (int i = 0; i < AntiAliasing::GetUpscalerCount() && !found; ++i)
                        if (norm(AntiAliasing::GetUpscalerInfo((UpscalerMode)i).Name) == norm(a[2]))
                            av = AntiAliasing::GetUpscalerAvailability((UpscalerMode)i), found = true;
                }
                if (!found) { err = "unknown method " + a[2]; return false; }
                Automation::Report(a[2] + (av.Available ? " available" : std::string(" unavailable: ") + av.Reason));
                const bool want = a[3] == "available";
                if (av.Available != want) { err = a[2] + (av.Available ? " is available" : std::string(" is unavailable: ") + av.Reason); return false; }
                std::string text;
                for (size_t i = 4; i < a.size(); ++i)
                    text += (text.empty() ? "" : " ") + a[i];
                if (!text.empty() && std::string(av.Reason).find(text) == std::string::npos) { err = std::string("reason is: ") + av.Reason; return false; }
                return true;
            }
            if (sub == "self_test")
            {
                const auto file = a.size() > 2 ? std::filesystem::path(a[2])
                                               : (Project::GetActive() ? Project::GetActiveProjectDirectory() / "Logs" : std::filesystem::path("Logs")) / "UpscalerSelfTest.txt";
                if (!UpscalerSelfTest::Start(file)) { err = "already running"; return false; }
                return true;
            }
            if (sub == "self_test_done")
            {
                if (UpscalerSelfTest::IsRunning()) { err = "running: " + UpscalerSelfTest::GetStatus(); return false; }
                return true;
            }
            const std::string& report = UpscalerSelfTest::GetLastReport();
            if (sub == "expect_report" && a.size() > 3)
            {
                std::istringstream lines(report);
                std::string line;
                while (std::getline(lines, line))
                {
                    std::istringstream words(line);
                    std::string status, kind, name;
                    words >> status >> kind >> name;
                    if (norm(name) == norm(a[2]) || (name.size() && norm(line).find(norm(kind) + norm(a[2])) != std::string::npos))
                    {
                        Automation::Report("REPORT " + line);
                        if (status != a[3]) { err = line; return false; }
                        return true;
                    }
                }
                err = "no report line for " + a[2];
                return false;
            }
            if (sub == "report_has_no" && a.size() > 2)
            {
                std::istringstream lines(report);
                std::string line;
                bool ok = !report.empty();
                while (std::getline(lines, line))
                    if (line.rfind(a[2] + " ", 0) == 0)
                    {
                        Automation::Report("REPORT " + line);
                        ok = false;
                    }
                if (!ok) err = report.empty() ? "no report" : "report has " + a[2] + " lines";
                return ok;
            }
            err = "unknown gpu subcommand " + sub;
            return false;
        });
        Automation::RegisterCommand("gpu_probe", [this](const Args& a, std::string& err) {
            // gpu_probe <brdf|viewport|sh|prefiltered>: reads GPU data back through the GL API (works on every back end)
            if (a.size() < 2) { err = "gpu_probe <brdf|viewport|sh|prefiltered>"; return false; }
            auto stats = [](const std::vector<float>& v, int comps, const std::string& what) {
                double mn[4] = { 1e30, 1e30, 1e30, 1e30 }, mx[4] = { -1e30, -1e30, -1e30, -1e30 }, sum[4] = {};
                size_t nan = 0, n = v.size() / (size_t)comps;
                for (size_t i = 0; i < n; ++i)
                    for (int c = 0; c < comps; ++c)
                    {
                        const float f = v[i * (size_t)comps + (size_t)c];
                        if (!std::isfinite(f)) { ++nan; continue; }
                        mn[c] = std::min(mn[c], (double)f); mx[c] = std::max(mx[c], (double)f); sum[c] += f;
                    }
                std::string r = "PROBE " + what + " texels=" + std::to_string(n) + " nonfinite=" + std::to_string(nan);
                char buf[160];
                for (int c = 0; c < comps; ++c)
                {
                    std::snprintf(buf, sizeof(buf), " c%d[min=%.4g max=%.4g mean=%.4g]", c, mn[c], mx[c], n ? sum[c] / (double)n : 0.0);
                    r += buf;
                }
                Automation::Report(r);
            };
            if (a[1] == "brdf")
            {
                const uint32_t id = EnvironmentMap::GetBRDFLUT();
                std::vector<float> data(256 * 256 * 2);
                glGetTextureImage(id, 0, GL_RG, GL_FLOAT, (GLsizei)(data.size() * sizeof(float)), data.data());
                stats(data, 2, "brdf");
                return true;
            }
            if (a[1] == "viewport" && m_ViewportPanel && m_ViewportPanel->GetFramebuffer())
            {
                auto fb = m_ViewportPanel->GetFramebuffer();
                const auto& spec = fb->GetSpecification();
                std::vector<float> data((size_t)spec.Width * spec.Height * 4);
                glGetTextureImage(fb->GetColorAttachmentRendererID(0), 0, GL_RGBA, GL_FLOAT, (GLsizei)(data.size() * sizeof(float)), data.data());
                stats(data, 4, "viewport");
                return true;
            }
            if (a[1] == "skybox")
            {
                // gpu_probe skybox [level]: all faces of the scene sky cube
                const auto& env = Renderer3D::GetEnvironment();
                if (!env.Skybox) { err = "no skybox"; return false; }
                const int level = a.size() > 2 ? std::atoi(a[2].c_str()) : 0;
                const uint32_t size = std::max(1u, env.Skybox->GetWidth() >> level);
                std::vector<float> all, face((size_t)size * size * 4);
                glBindTexture(GL_TEXTURE_CUBE_MAP, env.Skybox->GetRendererID());
                for (int f = 0; f < 6; ++f)
                {
                    glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, level, GL_RGBA, GL_FLOAT, face.data());
                    all.insert(all.end(), face.begin(), face.end());
                }
                glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
                stats(all, 4, "skybox_l" + std::to_string(level));
                return true;
            }
            if (a[1] == "sh" || a[1] == "prefiltered")
            {
                auto env = Renderer3D::GetActiveEnvironmentMap();
                if (!env) { err = "no environment map"; return false; }
                if (a[1] == "sh")
                {
                    std::vector<float> data;
                    for (const auto& c : env->GetIrradianceSH()) { data.push_back(c.x); data.push_back(c.y); data.push_back(c.z); }
                    stats(data, 3, "sh");
                    return true;
                }
                // The +X face of the prefiltered cube, level 0
                GLint size = 0;
                glBindTexture(GL_TEXTURE_CUBE_MAP, env->GetPrefilteredID());
                size = 128;
                std::vector<float> face((size_t)size * size * 4 * 6);
                glGetTextureImage(env->GetPrefilteredID(), 0, GL_RGBA, GL_FLOAT, (GLsizei)(face.size() * sizeof(float)), face.data());
                glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
                stats(face, 4, "prefiltered");
                return true;
            }
            err = "unknown probe " + a[1];
            return false;
        });
        Automation::RegisterCommand("shader_dump", [](const Args& a, std::string& err) {
            // shader_dump <stage 0|1> <source|glsl|spirv|hlsl|msl> <path>   (PBR shader)
            if (a.size() < 4) { err = "shader_dump <stage> <view> <path>"; return false; }
            auto shader = Renderer3D::GetPBRShader();
            if (!shader) { err = "no PBR shader"; return false; }
            std::string code = shader->GetStageCode(std::atoi(a[1].c_str()), a[2]);
            std::ofstream(a[3]) << code;
            Automation::Report("SHADER " + a[2] + " bytes=" + std::to_string(code.size()) + (shader->IsCompiledFromSPIRV() ? " spirv" : " direct"));
            return !code.empty() && code.rfind("//", 0) != 0;
        });
        Automation::RegisterCommand("ui", [this](const Args& a, std::string& err) {
            // ui create <Canvas|Panel|Image|Text|Button|Toggle|Slider|InputField|Dropdown|ScrollView|LayoutGroup> [name] [x y]
            // ui click <name>   (a real mouse click in the Game view)
            // ui drag <name> dx dy   (drag from the element's middle by screen pixels)
            // ui expect_rect <name> <x|y|w|h> <v | >v | <v>   ui expect_value <name> <v | >v | <v>   ui expect_selected <name|none>
            // ui font_lookups <clear | most allowed>   (how often drawing text asked the file system for a font since the clear)
            if (a.size() < 3 || !m_ActiveScene) { err = "ui create|click|drag|dump|expect_rect|expect_value|expect_selected ..."; return false; }
            static uint64_t s_FontLookups = 0;
            if (a[1] == "font_lookups")
            {
                const uint64_t n = FontAtlas::GetFileLookups() - s_FontLookups;
                if (a[2] == "clear")
                {
                    s_FontLookups = FontAtlas::GetFileLookups();
                    return true;
                }
                Automation::Report("UI font file lookups " + std::to_string(n));
                if (n > std::stoull(a[2]))
                {
                    err = std::to_string(n) + " font lookups in the file system";
                    return false;
                }
                return true;
            }
            auto find = [&](const std::string& name) {
                Entity found{};
                m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!found && tag.Tag == name) found = Entity{ id, m_ActiveScene.get() }; });
                return found;
            };
            // ui osk_click <key label>  (a real mouse click on the on-screen keyboard)   ui osk_expect
            // <open|closed>
            if (a[1] == "osk_click")
            {
                glm::vec4 r;
                if (!m_GamePanel || !UISystem::GetOnScreenKeyRect(a[2], r)) { err = "on-screen key not visible: " + a[2]; return false; }
                glm::vec2 p = m_GamePanel->RenderToScreen(glm::vec2(r.x + r.z * 0.5f, r.y + r.w * 0.5f));
                ImVec2 origin = ImGui::GetMainViewport()->Pos;
                return Automation::ExecuteCommandLine("click " + std::to_string((int)(p.x - origin.x)) + " " + std::to_string((int)(p.y - origin.y)), err);
            }
            if (a[1] == "expect_glyph_style")
            {
                const std::string style = InputGlyphs::StyleName(InputGlyphs::ActiveStyle());
                Automation::Report("UI glyph style " + style);
                if (style != a[2]) { err = "glyph style is " + style; return false; }
                return true;
            }
            if (a[1] == "osk_expect")
            {
                const bool open = UISystem::IsOnScreenKeyboardOpen();
                Automation::Report(std::string("UI osk ") + (open ? "open" : "closed"));
                if ((a[2] == "open") != open) { err = std::string("on-screen keyboard is ") + (open ? "open" : "closed"); return false; }
                return true;
            }
            auto compare = [&](float have, const std::string& want, const std::string& what) {
                Automation::Report("UI " + what + " = " + std::to_string(have));
                if (!want.empty() && (want[0] == '>' || want[0] == '<'))
                {
                    float w = std::stof(want.substr(1));
                    if (want[0] == '>' ? !(have > w) : !(have < w)) { err = what + " is " + std::to_string(have); return false; }
                    return true;
                }
                if (std::fabs(have - std::stof(want)) > 1.0f) { err = what + " is " + std::to_string(have); return false; }
                return true;
            };
            if (a[1] == "expect_selected")
            {
                Entity sel = UISystem::GetSelected(*m_ActiveScene);
                std::string name = sel ? sel.GetComponent<TagComponent>().Tag : std::string("none");
                Automation::Report("UI selected = " + name);
                if (name != a[2]) { err = "selected is " + name; return false; }
                return true;
            }
            if (a[1] == "create")
            {
                Entity e = a[2] == "Canvas" ? UISystem::CreateCanvas(*m_ActiveScene) : UISystem::CreateElement(*m_ActiveScene, a[2], Entity{});
                if (!e) { err = "unknown UI type"; return false; }
                if (a.size() > 3) e.GetComponent<TagComponent>().Tag = a[3];
                if (a.size() > 5 && e.HasComponent<RectTransformComponent>())
                    e.GetComponent<RectTransformComponent>().AnchoredPosition = { std::stof(a[4]), std::stof(a[5]) };
                return true;
            }
            Entity e = find(a[2]);
            if (!e) { err = "no entity " + a[2]; return false; }
            if (a[1] == "expect_rect" && a.size() > 4)
            {
                if (!e.HasComponent<RectTransformComponent>()) { err = "not UI"; return false; }
                const glm::vec4 r = e.GetComponent<RectTransformComponent>().ComputedRect;
                const float v = a[3] == "x" ? r.x : a[3] == "y" ? r.y : a[3] == "w" ? r.z : r.w;
                return compare(v, a[4], a[2] + "." + a[3]);
            }
            if (a[1] == "expect_value" && a.size() > 3)
            {
                float v = 0.0f;
                if (e.HasComponent<UIScrollbarComponent>()) v = e.GetComponent<UIScrollbarComponent>().Value;
                else if (e.HasComponent<UIScrollRectComponent>()) v = e.GetComponent<UIScrollRectComponent>().NormalizedPosition.y;
                else if (e.HasComponent<UISliderComponent>()) v = e.GetComponent<UISliderComponent>().Value;
                else { err = "no value"; return false; }
                // values 0..1: 0.02 instead of a 1-pixel tolerance
                if (!a[3].empty() && a[3][0] != '>' && a[3][0] != '<')
                {
                    Automation::Report("UI " + a[2] + ".value = " + std::to_string(v));
                    if (std::fabs(v - std::stof(a[3])) > 0.02f) { err = "value is " + std::to_string(v); return false; }
                    return true;
                }
                return compare(v, a[3], a[2] + ".value");
            }
            if (a[1] == "expect_pixel" && a.size() > 4)
            {
                // ui expect_pixel <name> <dx> <dy> [<r|g|b|a> <v | >v | <v> ...]: the colour of the point offset from the element centre
                // (canvas pixels)
                if (!m_GamePanel || !m_GamePanel->GetFramebuffer() || !e.HasComponent<RectTransformComponent>()) { err = "no game panel / not UI"; return false; }
                Entity canvas = e.GetParent();
                while (canvas && !canvas.HasComponent<CanvasComponent>()) canvas = canvas.GetParent();
                if (!canvas) { err = "no canvas"; return false; }
                glm::vec2 screen = m_GamePanel->GetViewportSize();
                float scale = UISystem::GetCanvasScaleFactor(canvas, screen);
                auto& rt = e.GetComponent<RectTransformComponent>();
                glm::vec2 local(rt.ComputedRect.z * 0.5f + std::stof(a[3]), rt.ComputedRect.w * 0.5f + std::stof(a[4]));
                glm::vec2 c = glm::vec2(rt.CanvasMatrix * glm::vec4(local, 0, 1)) * scale;
                auto fb = m_GamePanel->GetFramebuffer();
                const auto& spec = fb->GetSpecification();
                int px = (int)(c.x + 0.001f), py = (int)(c.y + 0.001f);   // a point on the border of two pixels: always the upper one
                if (px < 0 || py < 0 || px >= (int)spec.Width || py >= (int)spec.Height) { err = "point outside the view"; return false; }
                uint8_t rgba[4] = {};
                glGetTextureSubImage(fb->GetColorAttachmentRendererID(0), 0, px, py, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sizeof(rgba), rgba);
                Automation::Report("UIPIXEL " + a[2] + " = " + std::to_string(rgba[0]) + " " + std::to_string(rgba[1]) + " " + std::to_string(rgba[2]) + " " + std::to_string(rgba[3]));
                for (size_t i = 5; i + 1 < a.size(); i += 2)
                {
                    const int ch = a[i] == "r" ? 0 : a[i] == "g" ? 1 : a[i] == "b" ? 2 : 3;
                    const std::string& cond = a[i + 1];
                    const int have = rgba[ch];
                    bool ok = cond[0] == '>' ? have > std::stoi(cond.substr(1)) : cond[0] == '<' ? have < std::stoi(cond.substr(1)) : std::abs(have - std::stoi(cond)) <= 6;
                    if (!ok) { err = a[i] + " is " + std::to_string(have); return false; }
                }
                return true;
            }
            // ui drag_to <A> <xa> <ya> <B> <xb> <yb>: drag from A's local point to B's local point (a Graph Edit connection ...)
            if (a[1] == "drag_to" && a.size() > 7)
            {
                if (!m_GamePanel) { err = "no game panel"; return false; }
                auto toScreen = [&](Entity target, glm::vec2 local, glm::ivec2& out) {
                    if (!target || !target.HasComponent<RectTransformComponent>()) return false;
                    Entity canvas = target.GetParent();
                    while (canvas && !canvas.HasComponent<CanvasComponent>()) canvas = canvas.GetParent();
                    if (!canvas) return false;
                    const float scale = UISystem::GetCanvasScaleFactor(canvas, m_GamePanel->GetViewportSize());
                    const glm::vec2 c = glm::vec2(target.GetComponent<RectTransformComponent>().CanvasMatrix * glm::vec4(local, 0, 1)) * scale;
                    const glm::vec2 p = m_GamePanel->RenderToScreen(c);
                    const ImVec2 origin = ImGui::GetMainViewport()->Pos;
                    out = glm::ivec2((int)(p.x - origin.x), (int)(p.y - origin.y));
                    return true;
                };
                glm::ivec2 p0, p1;
                if (!toScreen(e, { std::stof(a[3]), std::stof(a[4]) }, p0) || !toScreen(find(a[5]), { std::stof(a[6]), std::stof(a[7]) }, p1))
                { err = "drag_to: element not found / not UI"; return false; }
                return Automation::ExecuteCommandLine("drag " + std::to_string(p0.x) + " " + std::to_string(p0.y) + " " + std::to_string(p1.x) + " " +
                                                      std::to_string(p1.y) + " 20", err);
            }
            // ui click_at <name> <x> <y>: in the element's local space (bottom-left origin, canvas units; negative values for menus
            // opening below)
            if (a[1] == "click" || (a[1] == "drag" && a.size() > 4) || (a[1] == "click_at" && a.size() > 4))
            {
                if (!m_GamePanel || !e.HasComponent<RectTransformComponent>()) { err = "no game panel / not UI"; return false; }
                Entity canvas = e.GetParent();
                while (canvas && !canvas.HasComponent<CanvasComponent>()) canvas = canvas.GetParent();
                if (!canvas) { err = "no canvas"; return false; }
                glm::vec2 screen = m_GamePanel->GetViewportSize();
                float scale = UISystem::GetCanvasScaleFactor(canvas, screen);
                auto& rt = e.GetComponent<RectTransformComponent>();
                const glm::vec2 at = a[1] == "click_at" ? glm::vec2(std::stof(a[3]), std::stof(a[4])) : glm::vec2(rt.ComputedRect.z * 0.5f, rt.ComputedRect.w * 0.5f);
                glm::vec2 c = glm::vec2(rt.CanvasMatrix * glm::vec4(at, 0, 1)) * scale;
                glm::vec2 p = m_GamePanel->RenderToScreen(c);
                ImVec2 origin = ImGui::GetMainViewport()->Pos;
                const int px = (int)(p.x - origin.x), py = (int)(p.y - origin.y);
                if (a[1] == "drag")
                    return Automation::ExecuteCommandLine("drag " + std::to_string(px) + " " + std::to_string(py) + " " +
                                                          std::to_string(px + std::stoi(a[3])) + " " + std::to_string(py + std::stoi(a[4])) + " 20", err);
                return Automation::ExecuteCommandLine("click " + std::to_string(px) + " " + std::to_string(py), err);
            }
            if (a[1] == "dump")
            {
                std::function<void(Entity, int)> dump = [&](Entity x, int d) {
                    std::string line(d * 2, ' ');
                    line += x.GetComponent<TagComponent>().Tag;
                    if (x.HasComponent<RectTransformComponent>())
                    {
                        auto& rt = x.GetComponent<RectTransformComponent>();
                        char buf[128];
                        snprintf(buf, sizeof(buf), " rect(%.0f,%.0f %.0fx%.0f)", rt.ComputedRect.x, rt.ComputedRect.y, rt.ComputedRect.z, rt.ComputedRect.w);
                        line += buf;
                    }
                    Automation::Report("UIDUMP " + line);
                    for (auto c : x.GetChildren()) dump(c, d + 1);
                };
                dump(e, 0);
                return true;
            }
            if (a[1] == "expect_clicks" && a.size() > 3)
            {
                if (!e.HasComponent<UIButtonComponent>()) { err = "not a button"; return false; }
                uint32_t n = e.GetComponent<UIButtonComponent>().ClickCount;
                Automation::Report("UI clicks " + a[2] + " = " + std::to_string(n));
                if ((int)n != std::atoi(a[3].c_str())) { err = "clicks " + std::to_string(n); return false; }
                return true;
            }
            if (a[1] == "expect_toggle" && a.size() > 3)
            {
                bool on = e.HasComponent<UIToggleComponent>() && e.GetComponent<UIToggleComponent>().IsOn;
                if (on != (a[3] == "on")) { err = std::string("toggle is ") + (on ? "on" : "off"); return false; }
                return true;
            }
            err = "unknown ui command";
            return false;
        });
        Automation::RegisterCommand("frame_selected", [this](const Args&, std::string&) {
            if (m_ViewportPanel) m_ViewportPanel->FrameSelected();
            return true;
        });
        Automation::RegisterCommand("material", [findByName](const Args& a, std::string& err) {
            // material assign <entity> <path.cqmat|path.cqphysmat>   (the same as dropping onto an object from the
            // Content Browser)
            // material expect <entity> <path|none>
            if (a.size() < 4 && !(a.size() == 3 && a[1] == "expect")) { err = "material assign|expect <entity> <path>"; return false; }
            Entity e = findByName(a[2]);
            if (!e) { err = "entity '" + a[2] + "' not found"; return false; }
            std::string path = a.size() > 3 ? a[3] : std::string();
            for (size_t i = 4; i < a.size(); ++i) path += " " + a[i];
            if (!path.empty() && path != "none" && std::filesystem::path(path).is_relative() && Project::GetActive())
                path = (Project::GetActiveProjectDirectory() / path).string();
            if (a[1] == "assign")
            {
                if (!AssetActions::ApplyToEntity(e, path)) { err = "cannot apply " + path; return false; }
                return true;
            }
            if (a[1] == "expect")
            {
                std::string have = e.HasComponent<MeshRendererComponent>() ? e.GetComponent<MeshRendererComponent>().MaterialPath : std::string();
                bool ok = (path == "none" || path.empty()) ? have.empty()
                        : std::filesystem::weakly_canonical(have) == std::filesystem::weakly_canonical(path);
                if (!ok) err = "material is '" + have + "'";
                return ok;
            }
            err = "unknown material command";
            return false;
        });
        // lighting generate | expect_done | asset <path.cqlighting|none> | default_params <path.cqlmparams|none> | expect_value <field>
        // <value>
        // xr buttons <0 left|1 right> <grip> <trigger> <teleport> (-1 free) | xr look <yaw> <pitch>: drive the XR Device Simulator
        Automation::RegisterCommand("xr", [this](const Args& a, std::string& err) {
            if (a.size() >= 6 && a[1] == "buttons")
            {
                XRInteraction::SetSimulatedButtons(std::stoi(a[2]), std::stoi(a[3]), std::stoi(a[4]), std::stoi(a[5]));
                return true;
            }
            if (a.size() >= 4 && a[1] == "look" && m_ActiveScene)
            {
                for (auto e : m_ActiveScene->m_Registry.view<XROriginComponent>())
                {
                    auto& o = m_ActiveScene->m_Registry.get<XROriginComponent>(e);
                    o.HeadYaw = std::stof(a[2]);
                    o.HeadPitch = std::stof(a[3]);
                    return true;
                }
                err = "no XR Origin";
                return false;
            }
            err = "xr buttons <hand> <grip> <trigger> <teleport> | xr look <yaw> <pitch>";
            return false;
        });
        // occlusion bake [cell size] | clear | expect_hidden <entity> <true|false> | expect_cells <n|>n> | visualize on|off
        Automation::RegisterCommand("occlusion", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_OcclusionPanel || !m_ActiveScene) { err = "occlusion bake|clear|expect_hidden|expect_cells|visualize"; return false; }
            m_OcclusionPanel->SetContext(m_ActiveScene.get());
            if (a[1] == "bake")
            {
                if (a.size() > 2) m_OcclusionPanel->Settings().CellSize = std::stof(a[2]);
                if (!m_OcclusionPanel->StartBake(err)) return false;
                // In automation it stays here until finished (the GL context is on this thread)
                while (m_OcclusionPanel->IsBaking()) m_OcclusionPanel->Tick();
                Automation::Report("OCCLUSION " + m_OcclusionPanel->Status());
                return m_ActiveScene->GetOcclusionData() != nullptr;
            }
            if (a[1] == "clear") { m_OcclusionPanel->Clear(); return true; }
            if (a[1] == "visualize" && a.size() > 2) { m_ActiveScene->SetOcclusionVisualize(a[2] == "on" || a[2] == "true"); return true; }
            if (a[1] == "expect_cells" && a.size() > 2)
            {
                auto d = m_ActiveScene->GetOcclusionData();
                const int n = d ? (int)d->Cells.size() : 0;
                Automation::Report("OCCLUSION cells = " + std::to_string(n));
                const bool ok = a[2][0] == '>' ? n > std::stoi(a[2].substr(1)) : n == std::stoi(a[2]);
                if (!ok) { err = "cells " + std::to_string(n); return false; }
                return true;
            }
            if (a[1] == "expect_hidden" && a.size() > 3)
            {
                Entity e;
                for (auto h : m_ActiveScene->m_Registry.view<TagComponent>())
                    if (m_ActiveScene->m_Registry.get<TagComponent>(h).Tag == a[2]) { e = Entity{ h, m_ActiveScene.get() }; break; }
                if (!e) { err = "no entity " + a[2]; return false; }
                // Compute from the main camera's position (or from the given eye point: expect_hidden <entity> <bool> <x> <y>
                // <z>)
                std::unordered_set<uint32_t> hidden;
                glm::vec3 eye;
                if (a.size() > 6)
                    eye = { std::stof(a[4]), std::stof(a[5]), std::stof(a[6]) };
                else
                {
                    Entity cam = m_ActiveScene->GetPrimaryCameraEntity();
                    if (!cam) { err = "no primary camera"; return false; }
                    eye = glm::vec3(cam.GetComponent<TransformComponent>().WorldTransform[3]);
                }
                OcclusionCulling::ComputeHidden(*m_ActiveScene, eye, hidden);
                WorldActors::ComputeCullHidden(*m_ActiveScene, eye, hidden);
                const bool got = hidden.count((uint32_t)(entt::entity)e) > 0, want = a[3] == "true";
                Automation::Report(std::string("OCCLUSION ") + a[2] + " hidden = " + (got ? "true" : "false") + " (hidden " + std::to_string(hidden.size()) + ")");
                if (got != want) { err = std::string("hidden is ") + (got ? "true" : "false"); return false; }
                return true;
            }
            // flags <entity> <occluder 0|1> <occludee 0|1>: makes the object Static + Unity Occluder Static / Occludee Static (the Object
            // tab)
            if (a[1] == "flags" && a.size() > 4)
            {
                for (auto h : m_ActiveScene->m_Registry.view<TagComponent>())
                {
                    auto& tag = m_ActiveScene->m_Registry.get<TagComponent>(h);
                    if (tag.Tag != a[2])
                        continue;
                    tag.IsStatic = true;
                    tag.StaticFlags = (a[3] == "1" ? TagComponent::kOccluderStatic : 0u) | (a[4] == "1" ? TagComponent::kOccludeeStatic : 0u);
                    return true;
                }
                err = "no entity " + a[2];
                return false;
            }
            err = "unknown occlusion command";
            return false;
        });
        Automation::RegisterCommand("lighting", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_LightingPanel || !m_ActiveScene) { err = "lighting generate|expect_done|asset|default_params|expect_value"; return false; }
            auto& b = m_ActiveScene->GetRenderSettings().Bake;
            auto abs = [](std::string p) {
                if (p == "none") return std::string();
                std::filesystem::path x(p);
                return (x.is_relative() && Project::GetActive() ? Project::GetActiveProjectDirectory() / x : x).string();
            };
            auto rest = [&](size_t from) { std::string p = a[from]; for (size_t i = from + 1; i < a.size(); ++i) p += " " + a[i]; return p; };
            if (a[1] == "generate") { m_LightingPanel->SetContext(m_ActiveScene); m_LightingPanel->GenerateLighting(); return true; }
            if (a[1] == "expect_done") { if (m_LightingPanel->IsBaking()) { err = "still baking"; return false; } return true; }
            // lighting expect_probes <n | >n>: the number of baked light probes (Adaptive Probe Volume + Light Probe
            // Group)
            if (a[1] == "expect_probes" && a.size() > 2)
            {
                auto apv = m_ActiveScene->GetAdaptiveProbeVolume();
                const int n = apv && apv->IsBaked() ? apv->GetTotalProbeCount() : 0;
                // The mean L00 (light level) and the number of valid probes: shows that the bake really captured
                // light
                glm::vec3 l00(0.0f);
                int valid = 0;
                for (int i = 0; i < n; ++i)
                {
                    l00 += apv->GetProbes()[i].SH.Coeffs[0] / (float)n;
                    valid += apv->GetProbes()[i].Valid ? 1 : 0;
                }
                char buf[160];
                std::snprintf(buf, sizeof(buf), "LIGHTING probes = %d (valid %d, mean L00 %.3f %.3f %.3f)", n, valid, l00.x, l00.y, l00.z);
                Automation::Report(buf);
                const bool ok = a[2][0] == '>' ? n > std::stoi(a[2].substr(1)) : n == std::stoi(a[2]);
                if (!ok) { err = "probes " + std::to_string(n); return false; }
                return true;
            }
            if (a[1] == "asset" && a.size() > 2)
            {
                b.SettingsAsset = abs(rest(2));
                if (!b.SettingsAsset.empty() && !SceneSerializer::LoadLightingSettings(b.SettingsAsset, b)) { err = "cannot read " + b.SettingsAsset; return false; }
                b.SettingsAsset = abs(rest(2));
                return true;
            }
            if (a[1] == "default_params" && a.size() > 2) { b.DefaultLightmapParameters = abs(rest(2)); return true; }
            if (a[1] == "expect_value" && a.size() > 3)
            {
                YAML::Node n = YAML::Load(SceneSerializer::LightingSettingsToString(b));
                const std::string have = n[a[2]] ? n[a[2]].as<std::string>() : std::string("<missing>");
                Automation::Report("LIGHTING " + a[2] + " = " + have);
                if (have != a[3]) { err = a[2] + " is " + have; return false; }
                return true;
            }
            err = "unknown lighting command";
            return false;
        });
        // select_asset <path>: select the asset (it opens in the Inspector; the same as clicking in the Content Browser)
        // bundle set <path> <name|none> | build | expect_file <path> | move_out <path> (move the file from the project to
        // Temp) | unload_all
        Automation::RegisterCommand("bundle", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !Project::GetActive()) { err = "bundle set|build|expect_file|move_out|unload_all"; return false; }
            const auto project = Project::GetActiveProjectDirectory();
            if (a[1] == "set" && a.size() > 3) { AssetBundleBuilder::SetBundleName(a[2], a[3] == "none" ? std::string() : a[3]); return true; }
            if (a[1] == "build") { if (!BuildAssetBundles()) { err = "build failed"; return false; } return true; }
            if (a[1] == "unload_all") { AssetBundles::UnloadAll(); return true; }
            std::error_code ec;
            if (a[1] == "expect_file" && a.size() > 2)
            {
                if (!std::filesystem::exists(project / a[2], ec)) { err = "missing " + a[2]; return false; }
                return true;
            }
            if (a[1] == "copy" && a.size() > 3)
            {
                std::filesystem::create_directories((project / a[3]).parent_path(), ec);
                // keep_time: the replaced file's write time stays, as when both came from one archive
                const auto time = std::filesystem::last_write_time(project / a[3], ec);
                const bool keepTime = !ec && a.size() > 4 && a[4] == "keep_time";
                std::filesystem::copy_file(project / a[2], project / a[3], std::filesystem::copy_options::overwrite_existing, ec);
                if (!ec && keepTime)
                    std::filesystem::last_write_time(project / a[3], time, ec);
                if (ec) { err = ec.message(); return false; }
                return true;
            }
            if (a[1] == "move_out" && a.size() > 2)
            {
                const auto from = project / a[2], to = project / "Temp" / std::filesystem::path(a[2]).filename();
                std::filesystem::create_directories(to.parent_path(), ec);
                std::filesystem::rename(from, to, ec);
                if (std::filesystem::exists(std::filesystem::path(from.string() + ".meta"), ec))
                    std::filesystem::rename(from.string() + ".meta", to.string() + ".meta", ec);
                if (ec) { err = ec.message(); return false; }
                return true;
            }
            err = "unknown bundle command";
            return false;
        });
        // vcs mode <none|git|perforce> | init_git | p4exe <path> | refresh | expect <path> <state> | lock|unlock|checkout|revert|add <path>
        Automation::RegisterCommand("vcs", [](const Args& a, std::string& err) {
            namespace VC = VersionControl;
            if (a.size() < 2 || !Project::GetActive()) { err = "vcs mode|init_git|p4exe|refresh|expect|lock|unlock|checkout|revert|add"; return false; }
            auto& cfg = Project::GetActive()->GetConfig().VersionControl;
            auto pathArg = [&](size_t i) {
                std::filesystem::path p = i < a.size() ? a[i] : std::string();
                if (p.is_relative()) p = Project::GetActiveProjectDirectory() / p;
                return p.string();
            };
            if (a[1] == "mode" && a.size() > 2) { cfg.Mode = a[2] == "git" ? 1 : a[2] == "perforce" ? 2 : 0; VC::Refresh(true); return true; }
            if (a[1] == "p4exe" && a.size() > 2) { cfg.P4Executable = a[2]; return true; }
            if (a[1] == "init_git") { std::string m; if (!VC::InitGitRepository(&m)) { err = m; return false; } return true; }
            if (a[1] == "refresh") { VC::Refresh(true); return true; }
            if (a[1] == "expect" && a.size() > 3)
            {
                VC::Refresh(true);
                const std::string got = VC::StateName(VC::Get(pathArg(2)).Status);
                std::string want = a[3];
                for (size_t i = 4; i < a.size(); ++i) want += " " + a[i];
                Automation::Report("VCS " + a[2] + " = " + got);
                if (got != want) { err = "state '" + got + "' expected '" + want + "'"; return false; }
                return true;
            }
            std::string message;
            bool ok = false;
            if (a[1] == "lock" && a.size() > 2) ok = VC::Lock(pathArg(2), &message);
            else if (a[1] == "unlock" && a.size() > 2) ok = VC::Unlock(pathArg(2), &message);
            else if (a[1] == "checkout" && a.size() > 2) ok = VC::CheckOut(pathArg(2), &message);
            else if (a[1] == "revert" && a.size() > 2) ok = VC::Revert(pathArg(2), &message);
            else if (a[1] == "add" && a.size() > 2) ok = VC::Add(pathArg(2), &message);
            else { err = "unknown vcs command"; return false; }
            Automation::Report("VCS " + a[1] + ": " + message);
            if (!ok) err = message;
            return ok;
        });
        VersionControlPanel::Get().RegisterAutomation();   // "vcsui": the Version Control window
        Automation::RegisterCommand("select_asset", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "select_asset <path>"; return false; }
            std::string p = a[1];
            for (size_t i = 2; i < a.size(); ++i) p += " " + a[i];
            std::filesystem::path x(p);
            if (x.is_relative() && Project::GetActive()) x = Project::GetActiveProjectDirectory() / x;
            if (!std::filesystem::exists(x)) { err = "no asset " + x.string(); return false; }
            EditorState::Get().SelectAsset(x.string());
            return true;
        });
        // material_preview [dominant <r|g|b> | color <r> <g> <b> [tol]]: was the material preview in the Inspector drawn; color: the mean
        // colour of the middle of the shape (0-1, sRGB, tol default 0.12)
        Automation::RegisterCommand("material_preview", [](const Args& a, std::string& err) {
            float rgb[3];
            int renders = 0;
            const bool ok = MaterialPreview::LastStats(rgb, renders);
            char line[160];
            std::snprintf(line, sizeof(line), "material preview: renders %d, center %.3f %.3f %.3f", renders, rgb[0], rgb[1], rgb[2]);
            Automation::Report(line);
            if (!ok) { err = "the material preview was not drawn (is a .cqmat selected?)"; return false; }
            if (a.size() >= 3 && a[1] == "save")
                return WriteProjectThumbnail(MaterialPreview::LastTexture(), 256, 256, a[2], 256, 256);
            // edge [min%] (313): the share of in-between (partly covered) pixels on the shape's silhouette; in a drawing without anti-aliasing
            // the silhouette pixels are either the background or the full shape colour (a stepped edge). mip <level>: that mipmap level exists
            // and the shape is visible there too (the small sphere in the Inspector header shrinks the texture to ~18 pixels; shrinking
            // without mipmaps made the edge pixelated)
            if (a.size() >= 2 && (a[1] == "edge" || a[1] == "mip"))
            {
                const uint32_t tex = MaterialPreview::LastTexture();
                if (!tex) { err = "no preview texture"; return false; }
                int level = 0;
                if (a[1] == "mip")
                {
                    if (a.size() < 3) { err = "material_preview mip <level>"; return false; }
                    level = std::atoi(a[2].c_str());
                }
                GLint w = 0, h = 0;
                glGetTextureLevelParameteriv(tex, level, GL_TEXTURE_WIDTH, &w);
                glGetTextureLevelParameteriv(tex, level, GL_TEXTURE_HEIGHT, &h);
                if (w <= 0 || h <= 0) { err = "the preview texture has no mip level " + std::to_string(level); return false; }
                std::vector<uint8_t> px((size_t)w * h * 4);
                glGetTextureImage(tex, level, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)px.size(), px.data());
                auto at = [&](int x, int y) { return &px[((size_t)y * w + x) * 4]; };
                const uint8_t* bg = at(0, 0);
                std::vector<int> d((size_t)w * h);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        const uint8_t* c = at(x, y);
                        d[(size_t)y * w + x] = std::max({ std::abs(c[0] - bg[0]), std::abs(c[1] - bg[1]), std::abs(c[2] - bg[2]) });
                    }
                if (a[1] == "mip")
                {
                    const int center = d[(size_t)(h / 2) * w + w / 2];
                    char m[160];
                    std::snprintf(m, sizeof(m), "material preview mip %d: %dx%d, center difference from background %d", level, w, h, center);
                    Automation::Report(m);
                    if (center < 30) { err = std::string("the shape is missing at this mip level: ") + m; return false; }
                    return true;
                }
                // The inner colour difference: the median of the shape pixels (difference > 40); silhouette: the shape side with one of its 4
                // neighbours in the background (difference < 8)
                std::vector<int> inside;
                for (int v : d)
                    if (v > 40)
                        inside.push_back(v);
                if (inside.empty()) { err = "no shape in the preview"; return false; }
                std::nth_element(inside.begin(), inside.begin() + inside.size() / 2, inside.end());
                const int full = inside[inside.size() / 2];
                int boundary = 0, partial = 0;
                for (int y = 1; y + 1 < h; ++y)
                    for (int x = 1; x + 1 < w; ++x)
                    {
                        const int v = d[(size_t)y * w + x];
                        if (v < 8)
                            continue;
                        const bool nearBg = d[(size_t)y * w + x - 1] < 8 || d[(size_t)y * w + x + 1] < 8 || d[(size_t)(y - 1) * w + x] < 8 || d[(size_t)(y + 1) * w + x] < 8;
                        if (!nearBg)
                            continue;
                        ++boundary;
                        partial += v < full * 0.7f;
                    }
                const float pct = boundary ? 100.0f * (float)partial / (float)boundary : 0.0f;
                char m[200];
                std::snprintf(m, sizeof(m), "material preview edge: %d silhouette pixels, %.1f%% partially covered (shape difference %d)", boundary, pct, full);
                Automation::Report(m);
                const float minPct = a.size() > 2 ? (float)std::atof(a[2].c_str()) : -1.0f;
                if (minPct >= 0.0f && pct < minPct) { err = std::string("the preview's edge is stair-stepped: ") + m; return false; }
                return true;
            }
            // mark | expect_same [tol]: is the preview the same frame to frame (300: it flickered while sharing the environment map with
            // the open scene)
            static float s_Marked[3] = { -1.0f, -1.0f, -1.0f };
            if (a.size() >= 2 && a[1] == "mark")
            {
                std::copy(rgb, rgb + 3, s_Marked);
                return true;
            }
            if (a.size() >= 2 && a[1] == "expect_same")
            {
                const float tol = a.size() > 2 ? std::stof(a[2]) : 0.002f;
                for (int c = 0; c < 3; ++c)
                    if (std::abs(rgb[c] - s_Marked[c]) > tol) { err = "the preview changed since mark"; return false; }
                return true;
            }
            // dominant <r|g|b>: that channel is at least 0.1 larger than the other two (a colour check independent of
            // the light / tone mapping)
            if (a.size() >= 3 && a[1] == "dominant")
            {
                const int c = a[2] == "r" ? 0 : a[2] == "g" ? 1 : 2;
                if (rgb[c] < rgb[(c + 1) % 3] + 0.1f || rgb[c] < rgb[(c + 2) % 3] + 0.1f) { err = std::string("not ") + a[2] + "-dominant: " + line; return false; }
            }
            if (a.size() >= 5 && a[1] == "color")
            {
                const float tol = a.size() > 5 ? (float)std::atof(a[5].c_str()) : 0.12f;
                for (int c = 0; c < 3; ++c)
                    if (std::abs(rgb[c] - (float)std::atof(a[2 + c].c_str())) > tol)
                    {
                        err = std::string("preview color differs: ") + line;
                        return false;
                    }
            }
            return true;
        });
        // expect_asset <path | <none>>: the file shown in the Inspector (the Content Browser
        // selection)
        Automation::RegisterCommand("expect_asset", [](const Args& a, std::string& err) {
            const std::string& cur = EditorState::Get().GetSelectedAsset();
            std::string want = a.size() > 1 ? a[1] : std::string("<none>");
            for (size_t i = 2; i < a.size(); ++i) want += " " + a[i];
            std::string got = cur.empty() ? std::string("<none>") : cur;
            if (want != "<none>" && !cur.empty())
            {
                std::filesystem::path w(want);
                if (w.is_relative() && Project::GetActive()) w = Project::GetActiveProjectDirectory() / w;
                std::error_code ec;
                if (std::filesystem::equivalent(w, cur, ec)) return true;
            }
            if (got == want) return true;
            err = "asset '" + got + "' expected '" + want + "'";
            return false;
        });
        // testrunner open | run_edit [method] | run_play [method] | expect <passed> <remaining>
        Automation::RegisterCommand("testrunner", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_TestRunnerPanel) { err = "testrunner open|run_edit|run_play|expect"; return false; }
            if (a[1] == "open") { m_TestRunnerPanel->GetIsOpen() = true; return true; }
            if (a[1] == "run_edit") { Scripting::TestRunner::RunEditMode(a.size() > 2 ? a[2] : ""); return true; }
            if (a[1] == "run_play")
            {
                Scripting::TestRunner::QueuePlayMode(a.size() > 2 ? a[2] : "");
                if (m_TestRunnerPanel->OnEnterPlay) m_TestRunnerPanel->OnEnterPlay();
                return true;
            }
            if (a[1] == "expect" && a.size() > 3)
            {
                const int p = Scripting::TestRunner::CountWithStatus(Scripting::TestRunner::Status::Passed);
                const int f = Scripting::TestRunner::CountWithStatus(Scripting::TestRunner::Status::Failed);
                std::string details;
                for (const auto& t : Scripting::TestRunner::Tests())
                    for (const auto& m : t.Messages)
                        details += " [" + t.Method + ": " + m + "]";
                Automation::Report("TESTS passed=" + std::to_string(p) + " failed=" + std::to_string(f) + details);
                if (p != std::atoi(a[2].c_str()) || f != std::atoi(a[3].c_str())) { err = "passed " + std::to_string(p) + " failed " + std::to_string(f); return false; }
                return true;
            }
            err = "unknown testrunner command";
            return false;
        });
        // nodeasset open <path> | connect <node> <pin> <node> <pin> | prop <node> <name> <value> | expect_nodes <n> | save
        Automation::RegisterCommand("nodeasset", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_NodeAssetPanel) { err = "nodeasset open|prop|save|expect_nodes ..."; return false; }
            auto& panel = *m_NodeAssetPanel;
            if (a[1] == "open" && a.size() >= 3)
            {
                panel.Open(AssetUI::Resolve(a[2]));
                panel.GetIsOpen() = true;
                if (panel.GetPath().empty()) { err = "cannot open " + a[2]; return false; }
                return true;
            }
            if (a[1] == "prop" && a.size() >= 5)
            {
                auto* n = panel.GetFile().Find(std::atoi(a[2].c_str()));
                if (!n) { err = "no node " + a[2]; return false; }
                n->Props[a[3]] = a[4];
                panel.MarkEdited();
                return true;
            }
            if (a[1] == "save")
                return panel.Save();
            if (a[1] == "expect_nodes" && a.size() >= 3)
            {
                if ((int)panel.GetFile().Nodes.size() != std::atoi(a[2].c_str())) { err = "nodes: " + std::to_string(panel.GetFile().Nodes.size()); return false; }
                return true;
            }
            err = "unknown nodeasset command";
            return false;
        });
        // editor_utility <path>: run an Editor Utility script in the editor scene
        Automation::RegisterCommand("editor_utility", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ActiveScene) { err = "editor_utility <path>"; return false; }
            return Scripting::TestRunner::RunEditorUtility(AssetUI::Resolve(a[1]).string(), m_ActiveScene.get(), &err);
        });
        // pose_capture <path.cqpose>: the same as Capture Pose in the Inspector (with the entity's Model / Clip / Time / Pose
        // Name fields)
        Automation::RegisterCommand("pose_capture", [](const Args& a, std::string& err) {
            SimpleAssets::Data data;
            if (a.size() < 2 || !SimpleAssets::Load(a[1], data)) { err = "pose_capture <path.cqpose>"; return false; }
            if (!AnimationAssets::CapturePose(a[1], data.Str("Model"), data.Str("Clip"), data.Float("Time"), data.Str("Pose Name"))) { err = "capture failed"; return false; }
            return true;
        });
        // psinfo <entity>: the resolved texture sheet settings of the Particle System
        Automation::RegisterCommand("psinfo", [findByName](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "psinfo <entity>"; return false; }
            Entity e = findByName(a[1]);
            if (!e || !e.HasComponent<ParticleSystemComponent>()) { err = "no particle system"; return false; }
            const auto& ps = e.GetComponent<ParticleSystemComponent>();
            Automation::Report("PS sheet=" + std::to_string((int)ps.TextureSheetEnabled) + " tiles=" + std::to_string(ps.Tiles.x) + "x" + std::to_string(ps.Tiles.y) + " cycles=" + std::to_string(ps.AnimationCycles) + " texture=" + ps.TexturePath);
            return true;
        });
        // soundinfo <entity>: the resolved sound asset values of the Audio Source
        Automation::RegisterCommand("soundinfo", [this, findByName](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ActiveScene) { err = "soundinfo <entity>"; return false; }
            Entity e = findByName(a[1]);
            if (!e || !e.HasComponent<AudioSourceComponent>()) { err = "no audio source"; return false; }
            const auto& c = e.GetComponent<AudioSourceComponent>();
            std::string line = "SOUND clip=" + c.ContainerClip + " vol=" + std::to_string(c.ContainerVolume) + " pitch=" + std::to_string(c.ContainerPitch) +
                               " max=" + std::to_string(c.MaxDistance) + " min=" + std::to_string(c.MinDistance) + " playing=" + std::to_string((int)c.IsPlaying);
            if (e.HasComponent<SoundSettingsComponent>())
            {
                const auto& ss = e.GetComponent<SoundSettingsComponent>();
                line += " gain=" + std::to_string(ss.Gain) + " classPitch=" + std::to_string(ss.Pitch);
            }
            if (e.HasComponent<SoundConcurrencyComponent>())
                line += " conMax=" + std::to_string(e.GetComponent<SoundConcurrencyComponent>().MaxCount);
            if (e.HasComponent<AudioReverbFilterComponent>())
                line += " reverbDecay=" + std::to_string(e.GetComponent<AudioReverbFilterComponent>().DecayTime);
            Automation::Report(line);
            return true;
        });
        // search_set <text> | search_expect <text>: the Content Browser search box
        Automation::RegisterCommand("search_set", [this](const Args& a, std::string&) { if (m_ContentBrowserPanel) m_ContentBrowserPanel->SetSearch(a.size() > 1 ? a[1] : ""); return true; });
        Automation::RegisterCommand("search_expect", [this](const Args& a, std::string& err) {
            const std::string got = m_ContentBrowserPanel ? m_ContentBrowserPanel->GetSearch() : "";
            const std::string want = a.size() > 1 ? a[1] : "";
            if (got != want) { err = "search is '" + got + "'"; return false; }
            return true;
        });
        // open_asset <path>: the same as a double click in the Content Browser
        Automation::RegisterCommand("open_asset", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ContentBrowserPanel) { err = "open_asset <path>"; return false; }
            m_ContentBrowserPanel->OpenFile(AssetUI::Resolve(a[1]));
            return true;
        });
        // place_entry <path> <u> <v>: drop a Create menu entry onto the surface at the Viewport's (u, v) point (the same as drag and
        // drop). place_drag <path> <u> <v> hold|drop: a drag frame (hold: the preview; removed if not called for a frame, drop: placed).
        // The path can be written without icons and with "/" separators: "3D Object/Cube"
        Automation::RegisterCommand("place_entry", [this](const Args& a, std::string& err) {
            if (a.size() < 4 || !m_ViewportPanel) { err = "place_entry <menu path> <u> <v>"; return false; }
            const glm::vec2* b = m_ViewportPanel->GetViewportBounds();
            const ImVec2 p(b[0].x + (b[1].x - b[0].x) * std::stof(a[2]), b[0].y + (b[1].y - b[0].y) * std::stof(a[3]));
            Entity e = m_ViewportPanel->PlaceCreateEntry(a[1], p);
            if (!e) { err = "cannot place " + a[1]; return false; }
            const glm::vec3 pos = e.GetComponent<TransformComponent>().Position;
            char buf[160];
            snprintf(buf, sizeof(buf), "PLACED %s at (%.3f, %.3f, %.3f)", e.GetComponent<TagComponent>().Tag.c_str(), pos.x, pos.y, pos.z);
            Automation::Report(buf);
            Automation::WaitFrames(2);
            return true;
        });
        Automation::RegisterCommand("place_drag", [this](const Args& a, std::string& err) {
            if (a.size() < 5 || !m_ViewportPanel) { err = "place_drag <menu path> <u> <v> hold|drop"; return false; }
            const glm::vec2* b = m_ViewportPanel->GetViewportBounds();
            const ImVec2 p(b[0].x + (b[1].x - b[0].x) * std::stof(a[2]), b[0].y + (b[1].y - b[0].y) * std::stof(a[3]));
            m_ViewportPanel->UpdatePlacementDrag(a[1], p, a[4] == "drop");
            return true;
        });
        // place_drag_path <menu path> <u0> <v0> <u1> <v1> <frames> [hold]: the entry is dragged frame by frame in the Viewport from (u0, v0)
        // to (u1, v1) and released on the last frame; hold: not released, the cursor waits at the last point (the next place_drag_path
        // continues the same drag). It does not wait: so a screenshot can be taken every frame while the drag goes on
        Automation::RegisterCommand("place_drag_path", [this](const Args& a, std::string& err) {
            if (a.size() < 7 || !m_ViewportPanel) { err = "place_drag_path <menu path> <u0> <v0> <u1> <v1> <frames> [hold]"; return false; }
            auto& d = s_AutomationPlaceDrag;
            d.Entry = a[1];
            d.From = { std::stof(a[2]), std::stof(a[3]) };
            d.To = { std::stof(a[4]), std::stof(a[5]) };
            d.Frames = std::max(1, std::stoi(a[6]));
            d.Done = 0;
            d.Hold = a.size() >= 8 && a[7] == "hold";
            d.Active = true;
            return true;
        });
        // spawn_asset <path> [x y z]: drop the asset into the scene (the same code as dragging into the Viewport /
        // Hierarchy)
        Automation::RegisterCommand("spawn_asset", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ActiveScene) { err = "spawn_asset <path> [x y z]"; return false; }
            const std::string path = AssetUI::Resolve(a[1]).string();
            glm::vec3 pos(0.0f);
            const bool hasPos = a.size() >= 5;
            if (hasPos)
                pos = { std::stof(a[2]), std::stof(a[3]), std::stof(a[4]) };
            Entity created = AssetActions::SpawnFromAsset(m_ActiveScene.get(), path, Entity{}, hasPos ? &pos : nullptr);
            if (!created) { err = "cannot spawn " + path; return false; }
            Automation::WaitFrames(2);
            return true;
        });
        // create_asset <type>: the same code as the entry in the Content Browser context menu (into the current
        // folder); reports the path
        Automation::RegisterCommand("create_asset", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ContentBrowserPanel) { err = "create_asset <kind>"; return false; }
            const std::filesystem::path path = m_ContentBrowserPanel->CreateAssetOfKind(a[1]);
            if (path.empty()) { err = "could not create " + a[1]; return false; }
            Automation::Report("CREATED " + path.string());
            return true;
        });
        // content copy|cut <path> | paste <folder> | refs <path> | deps <path> | scene_refs <path> | expect_results <N>
        //   | export <output.cqpackage> <paths...> | import <package> | reimport <path> | reimport_all | properties <path>
        //   | extract <model> | additive <scene> | exists <path> <0|1> | select <path>
        //   | scan_mark | expect_scans <max> | expect_scan_rate <max per second> | expect_tree <folder> <0|1>
        //   | make_files <folder> <count> | expect_drawn <max> | list_view <0|1> | expect_listed <file> <0|1>
        // The Content Browser context menu operations themselves (without the file dialogs); the paths may be project-relative
        Automation::RegisterCommand("content", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ContentBrowserPanel) { err = "content <command> ..."; return false; }
            auto& cb = *m_ContentBrowserPanel;
            auto abs = [](const std::string& p) {
                std::filesystem::path x(p);
                return (x.is_relative() && Project::GetActive() ? Project::GetActiveProjectDirectory() / x : x);
            };
            const std::string& op = a[1];
            // content scan_mark | content expect_scans <max>: the file system reads of the panel since the mark (folder listings, a folder's
            // emptiness, tree nodes, the existence check; Liste 4: an idle editor read ~18 folders a frame)
            // content expect_scan_rate <max per second>: the same reads per second since the mark (the panel reads once a second, so the rate does not
            // depend on the frame rate: the Windows probe's software device draws ~35 idle frames a second, the old code read every frame)
            static std::chrono::steady_clock::time_point s_ScanMark{};
            if (op == "scan_mark") { cb.ResetFileSystemReads(); s_ScanMark = std::chrono::steady_clock::now(); return true; }
            if (op == "expect_scans" && a.size() > 2)
            {
                const uint64_t reads = cb.GetFileSystemReads(), limit = (uint64_t)std::stoull(a[2]);
                Automation::Report("CONTENT file system reads " + std::to_string(reads));
                if (reads > limit) { err = "file system reads " + std::to_string(reads) + " > " + a[2]; return false; }
                return true;
            }
            // content make_files <folder> <count>: a folder with Data_000.json, Data_001.json ... (a crowded folder)
            if (op == "make_files" && a.size() > 3)
            {
                const std::filesystem::path folder = abs(a[2]);
                std::error_code ec;
                std::filesystem::create_directories(folder, ec);
                for (int i = 0; i < std::stoi(a[3]); ++i)
                {
                    char name[32];
                    std::snprintf(name, sizeof(name), "Data_%03d.json", i);
                    std::ofstream(folder / name) << "{}";
                }
                return true;
            }
            // content expect_listed <file> <0|1>: the open folder shows the file
            if (op == "expect_listed" && a.size() > 3)
            {
                const bool listed = cb.Lists(abs(a[2]));
                if (listed != (a[3] == "1")) { err = a[2] + (listed ? " is shown" : " is not shown"); return false; }
                return true;
            }
            if (op == "list_view" && a.size() > 2) { cb.SetListView(a[2] == "1"); return true; }
            // content expect_drawn <max>: so many items at most were drawn in the last frame (those far out of view are only placed), and at least one
            if (op == "expect_drawn" && a.size() > 2)
            {
                const int drawn = cb.GetDrawnItems();
                Automation::Report("CONTENT items drawn " + std::to_string(drawn));
                if (drawn < 1 || drawn > std::stoi(a[2])) { err = std::to_string(drawn) + " items drawn, expected 1 to " + a[2]; return false; }
                return true;
            }
            // content expect_tree <folder> <0|1>: the folder tree has a row for the folder (its parent is open in the tree)
            if (op == "expect_tree" && a.size() > 3)
            {
                const bool listed = cb.TreeLists(abs(a[2]));
                if (listed != (a[3] == "1")) { err = a[2] + (listed ? " is in the folder tree" : " is not in the folder tree"); return false; }
                return true;
            }
            if (op == "expect_scan_rate" && a.size() > 2)
            {
                const double seconds = std::max(1e-3, std::chrono::duration<double>(std::chrono::steady_clock::now() - s_ScanMark).count());
                const double rate = (double)cb.GetFileSystemReads() / seconds, limit = std::stod(a[2]);
                Automation::Report("CONTENT file system reads " + std::to_string(cb.GetFileSystemReads()) + " in " + std::to_string(seconds) + " s (" +
                                   std::to_string(rate) + " a second)");
                if (rate > limit) { err = "file system reads " + std::to_string(rate) + " a second > " + a[2]; return false; }
                return true;
            }
            if ((op == "copy" || op == "cut") && a.size() > 2) { cb.CopyAssets({ abs(a[2]) }, op == "cut"); return true; }
            // content rename <path> <new name (without extension)> | content move <path> <folder>: as in the Content Browser (the
            // references are updated)
            if (op == "rename" && a.size() > 3)
            {
                if (!cb.RenameAsset(abs(a[2]), a[3])) { err = "rename failed"; return false; }
                return true;
            }
            if (op == "move" && a.size() > 3)
            {
                if (!cb.MoveAsset(abs(a[2]), abs(a[3]))) { err = "move failed"; return false; }
                return true;
            }
            if (op == "paste" && a.size() > 2)
            {
                if (!cb.PasteInto(abs(a[2]))) { err = "paste failed"; return false; }
                return true;
            }
            if ((op == "refs" || op == "deps") && a.size() > 2)
            {
                const auto p = abs(a[2]);
                auto list = op == "refs" ? cb.FindReferencesInProject(p) : cb.CollectDependencies(p);
                std::string names;
                for (const auto& f : list)
                    names += " " + f.filename().string();
                Automation::Report((op == "refs" ? "REFS " : "DEPS ") + std::to_string(list.size()) + ":" + names);
                cb.ShowResults((op == "refs" ? "References to " : "Dependencies of ") + p.filename().string(), list);
                return true;
            }
            // search <text> | expect_search_empty: the Content Browser's search box (302: it must not carry over when switching
            // to another project)
            if (op == "search" && a.size() > 2)
            {
                cb.SetSearch(a[2]);
                return true;
            }
            if (op == "expect_search_empty")
            {
                if (cb.GetSearch()[0] != '\0') { err = std::string("search box is '") + cb.GetSearch() + "'"; return false; }
                return true;
            }
            if (op == "expect_results" && a.size() > 2)
            {
                const int want = std::atoi(a[2].c_str());
                if ((int)cb.GetResults().size() != want) { err = "results " + std::to_string(cb.GetResults().size()) + " != " + a[2]; return false; }
                return true;
            }
            if (op == "scene_refs" && a.size() > 2)
            {
                const int n = ContentBrowserPanel::s_FindReferencesInScene ? ContentBrowserPanel::s_FindReferencesInScene(abs(a[2]).string()) : -1;
                Automation::Report("SCENE_REFS " + std::to_string(n));
                if (a.size() > 3 && n != std::atoi(a[3].c_str())) { err = "scene refs " + std::to_string(n); return false; }
                return true;
            }
            if (op == "export" && a.size() > 3)
            {
                std::vector<std::filesystem::path> files;
                for (size_t i = 3; i < a.size(); ++i)
                {
                    const auto p = abs(a[i]);
                    std::error_code ec;
                    if (std::filesystem::is_directory(p, ec))
                    {
                        for (std::filesystem::recursive_directory_iterator it(p, ec), end; !ec && it != end; it.increment(ec))
                            if (it->is_regular_file(ec) && it->path().extension() != ".meta")
                                files.push_back(it->path());
                    }
                    else
                        for (const auto& d : cb.CollectDependencies(p))
                            files.push_back(d);
                }
                std::string error;
                if (!cb.ExportPackage(files, abs(a[2]), &error)) { err = error; return false; }
                Automation::Report("EXPORTED " + std::to_string(files.size()));
                return true;
            }
            if (op == "import" && a.size() > 2)
            {
                std::string error;
                if (!cb.BeginImportPackage(abs(a[2]), &error)) { err = error; return false; }
                if (a.size() > 3 && a[3] == "dialog")
                    return true;   // keep the window open (a screenshot)
                Automation::Report("IMPORTED " + std::to_string(cb.CommitImportPackage()));
                return true;
            }
            if (op == "reimport" && a.size() > 2) { cb.Reimport(abs(a[2])); return true; }
            if (op == "reimport_all") { cb.ReimportAll(); return true; }
            if (op == "properties" && a.size() > 2) { cb.OpenProperties(abs(a[2])); return true; }
            if (op == "extract" && a.size() > 2)
            {
                if (!cb.ExtractModelMaterials(abs(a[2]))) { err = "extract failed"; return false; }
                return true;
            }
            if (op == "additive" && a.size() > 2)
            {
                if (!ContentBrowserPanel::s_OpenSceneAdditive || !ContentBrowserPanel::s_OpenSceneAdditive(abs(a[2]).string())) { err = "additive failed"; return false; }
                return true;
            }
            if (op == "exists" && a.size() > 3)
            {
                std::error_code ec;
                const bool e = std::filesystem::exists(abs(a[2]), ec);
                Automation::Report("EXISTS " + a[2] + " = " + (e ? "1" : "0"));
                if (e != (a[3] == "1")) { err = a[2] + (e ? " exists" : " is missing"); return false; }
                return true;
            }
            if (op == "select" && a.size() > 2) { cb.SelectAndReveal(abs(a[2])); return true; }
            err = "unknown content command " + op;
            return false;
        });
        // inputactions open <path> | add_map [name] | add_action <map> [name] | add_binding <map> <action> <path>
        //   | add_composite <map> <action> <2DVector|1DAxis|OneModifier|TwoModifiers> [part paths...]
        //   | kind <map> <action> <Value|Button|PassThrough> [Any|Button|Axis|Vector2]
        //   | interactions|processors <map> <action> <binding|-1> <string|none> | path <map> <action> <binding> <path>
        //   | select <map> [action] [binding] | rename <name> | delete | duplicate | undo | redo | save | autosave <0|1>
        //   | scheme <name|all> | add_scheme <name> <devices...> | expect_dirty <0|1> | projectwide <path|none>
        //   | expect <file> <map> <action> <bindings N | kind K | interactions S | path B P | groups B G>
        // Map / action: a name or an index. The same edit operations as the window's buttons.
        Automation::RegisterCommand("inputactions", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_InputActionsEditor) { err = "inputactions <command> ..."; return false; }
            auto& ed = *m_InputActionsEditor;
            auto abs = [](const std::string& p) {
                std::filesystem::path x(p);
                return (x.is_relative() && Project::GetActive() ? Project::GetActiveProjectDirectory() / x : x).string();
            };
            auto isNum = [](const std::string& t) { return !t.empty() && (std::isdigit((unsigned char)t[0]) || (t[0] == '-' && t.size() > 1)); };
            auto mapIndex = [&](const InputActionAssetData& d, const std::string& m) {
                if (isNum(m)) return std::atoi(m.c_str());
                for (size_t i = 0; i < d.Maps.size(); ++i) if (d.Maps[i].Name == m) return (int)i;
                return -1;
            };
            auto actionIndex = [&](const InputActionAssetData& d, int mi, const std::string& n) {
                if (mi < 0 || mi >= (int)d.Maps.size()) return -1;
                if (isNum(n)) return std::atoi(n.c_str());
                const auto& acts = d.Maps[(size_t)mi].Actions;
                for (size_t i = 0; i < acts.size(); ++i) if (acts[i].Name == n) return (int)i;
                return -1;
            };
            auto rest = [&](size_t from) { std::string r; for (size_t i = from; i < a.size(); ++i) r += (i > from ? " " : "") + a[i]; return r; };
            const std::string& c = a[1];
            if (c == "open" && a.size() > 2)
            {
                if (!ed.Open(abs(rest(2)))) { err = "cannot open " + rest(2); return false; }
                m_PendingFocusWindow = "###InputActionsEditor";
                return true;
            }
            if (c == "add_map") return ed.AddMap(a.size() > 2 ? rest(2) : std::string()) >= 0;
            if (c == "add_action" && a.size() > 2)
            {
                const int mi = mapIndex(ed.Data(), a[2]);
                if (ed.AddAction(mi, a.size() > 3 ? rest(3) : std::string()) < 0) { err = "no map " + a[2]; return false; }
                return true;
            }
            if ((c == "add_binding" || c == "add_composite" || c == "kind" || c == "interactions" || c == "processors" || c == "path") && a.size() > 3)
            {
                const int mi = mapIndex(ed.Data(), a[2]);
                const int ai = actionIndex(ed.Data(), mi, a[3]);
                if (ai < 0) { err = "no action " + a[3] + " in " + a[2]; return false; }
                if (c == "add_binding") return a.size() > 4 && ed.AddBinding(mi, ai, a[4]) >= 0;
                if (c == "add_composite" && a.size() > 4)
                {
                    std::vector<std::string> parts(a.begin() + 5, a.end());
                    if (ed.AddComposite(mi, ai, a[4], parts) < 0) { err = "bad composite " + a[4]; return false; }
                    return true;
                }
                if (c == "kind" && a.size() > 4)
                {
                    const std::string& k = a[4];
                    InputActionKind kind = k == "Value" ? InputActionKind::Value : k == "PassThrough" ? InputActionKind::PassThrough : InputActionKind::Button;
                    const std::string ctl = a.size() > 5 ? a[5] : std::string("Any");
                    InputControlKind control = ctl == "Button" ? InputControlKind::Button : ctl == "Axis" ? InputControlKind::Axis
                                             : ctl == "Vector2" ? InputControlKind::Vector2 : InputControlKind::Any;
                    return ed.SetActionKind(mi, ai, kind, control);
                }
                if ((c == "interactions" || c == "processors") && a.size() > 5)
                {
                    const std::string spec = rest(5) == "none" ? std::string() : rest(5);
                    const int bi = std::atoi(a[4].c_str());
                    return c == "interactions" ? ed.SetInteractions(mi, ai, bi, spec) : ed.SetProcessors(mi, ai, bi, spec);
                }
                if (c == "path" && a.size() > 5)
                    return ed.SetBindingPath(mi, ai, std::atoi(a[4].c_str()), a[5]);
            }
            if (c == "select" && a.size() > 2)
            {
                const int mi = mapIndex(ed.Data(), a[2]);
                const int ai = a.size() > 3 ? actionIndex(ed.Data(), mi, a[3]) : -1;
                ed.Select(mi, ai, a.size() > 4 ? std::atoi(a[4].c_str()) : -1);
                return true;
            }
            if (c == "rename" && a.size() > 2) return ed.RenameSelection(rest(2));
            if (c == "delete") return ed.DeleteSelection();
            if (c == "duplicate") return ed.DuplicateSelection();
            if (c == "undo") { if (!ed.Undo()) { err = "nothing to undo"; return false; } return true; }
            if (c == "redo") { if (!ed.Redo()) { err = "nothing to redo"; return false; } return true; }
            if (c == "save") return ed.Save();
            if (c == "autosave" && a.size() > 2) { ed.SetAutoSave(a[2] == "1"); return true; }
            if (c == "scheme" && a.size() > 2) { ed.SetScheme(a[2] == "all" ? std::string() : rest(2)); return true; }
            if (c == "add_scheme" && a.size() > 3) return ed.AddScheme(a[2], std::vector<std::string>(a.begin() + 3, a.end()));
            if (c == "expect_dirty" && a.size() > 2)
            {
                if (ed.IsDirty() != (a[2] == "1")) { err = std::string("dirty is ") + (ed.IsDirty() ? "1" : "0"); return false; }
                return true;
            }
            if (c == "projectwide" && a.size() > 2)
            {
                ProjectSettings::ProjectWideActions() = a[2] == "none" ? std::string() : rest(2);
                ProjectSettings::Apply();
                return true;
            }
            if (c == "expect" && a.size() > 6)
            {
                InputActionAssetData d;
                if (!InputActionAssets::Load(abs(a[2]), d)) { err = "cannot read " + a[2]; return false; }
                const int mi = mapIndex(d, a[3]);
                const int ai = actionIndex(d, mi, a[4]);
                if (ai < 0 || ai >= (int)d.Maps[(size_t)mi].Actions.size()) { err = "no action " + a[4]; return false; }
                const auto& act = d.Maps[(size_t)mi].Actions[(size_t)ai];
                std::string have;
                const std::string& what = a[5];
                if (what == "bindings") have = std::to_string(act.Bindings.size());
                else if (what == "kind") have = InputActionAssets::KindName(act.Kind) + std::string("/") + InputActionAssets::ControlName(act.Control);
                else if (what == "interactions") have = act.Interactions.empty() ? "none" : act.Interactions;
                else if ((what == "path" || what == "groups" || what == "processors" || what == "binteractions") && a.size() > 7)
                {
                    const int bi = std::atoi(a[6].c_str());
                    if (bi < 0 || bi >= (int)act.Bindings.size()) { err = "no binding " + a[6]; return false; }
                    const auto& b = act.Bindings[(size_t)bi];
                    if (what == "path") have = b.Path.empty() ? "none" : b.Path;
                    else if (what == "processors") have = b.Processors.empty() ? "none" : b.Processors;
                    else if (what == "binteractions") have = b.Interactions.empty() ? "none" : b.Interactions;
                    else { for (size_t g = 0; g < b.Groups.size(); ++g) have += (g ? ";" : "") + b.Groups[g]; if (have.empty()) have = "none"; }
                    const std::string want = rest(7);
                    Automation::Report("INPUTACTIONS " + what + " = " + have);
                    if (have != want) { err = what + " is " + have + ", expected " + want; return false; }
                    return true;
                }
                const std::string want = rest(6);
                Automation::Report("INPUTACTIONS " + what + " = " + have);
                if (have != want) { err = what + " is " + have + ", expected " + want; return false; }
                return true;
            }
            err = "unknown inputactions command " + c;
            return false;
        });
        // sprite_atlas pack <atlas> | pack_all | expect <texture> <in|out>: whether the image is drawn from
        // the atlas
        Automation::RegisterCommand("sprite_atlas", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "sprite_atlas pack <atlas>|pack_all|expect <texture> <in|out>"; return false; }
            auto abs = [](const std::string& p) {
                std::filesystem::path x(p);
                return (x.is_relative() && Project::GetActive() ? Project::GetActiveProjectDirectory() / x : x).string();
            };
            if (a[1] == "pack" && a.size() > 2)
            {
                std::string error;
                if (!SpriteAtlases::Pack(abs(a[2]), &error)) { err = error; return false; }
                return true;
            }
            if (a[1] == "pack_all") { Automation::Report("ATLAS packed " + std::to_string(SpriteAtlases::PackAllIfStale())); return true; }
            if (a[1] == "expect" && a.size() > 3)
            {
                SpriteAtlases::Lookup l;
                const bool in = SpriteAtlases::Find(abs(a[2]), l);
                Automation::Report(std::string("ATLAS ") + a[2] + (in ? " in atlas at " + std::to_string((int)l.Offset.x) + "," + std::to_string((int)l.Offset.y) : " not in an atlas"));
                if (in != (a[3] == "in")) { err = in ? "texture is in an atlas" : "texture is not in an atlas"; return false; }
                return true;
            }
            err = "unknown sprite_atlas command";
            return false;
        });
        // new_scene_from_template <template.cqscenetemplate | builtin:basic | builtin:empty>  (Create in the File > New Scene
        // window)
        Automation::RegisterCommand("new_scene_from_template", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "new_scene_from_template <path|builtin:basic|builtin:empty>"; return false; }
            std::string choice = a[1];
            for (size_t i = 2; i < a.size(); ++i) choice += " " + a[i];
            if (choice.rfind("builtin:", 0) != 0)
                choice = SceneTemplates::Resolve(choice).string();
            if (!CreateNewScene(choice)) { err = "cannot create a scene from " + choice; return false; }
            return true;
        });
        // new_scene_dialog: open the File > New Scene window (in automation too)
        Automation::RegisterCommand("new_scene_dialog", [this](const Args&, std::string&) { m_OpenNewSceneDialog = true; return true; });
        // material_bake [folder=Assets/Materials]: deduplicates the embedded (Instance) materials in the scene by
        // content, writes them into .cqmat files and assigns them to the Mesh Renderers (old scene / template
        // migration)
        Automation::RegisterCommand("material_bake", [this](const Args& a, std::string& err) {
            if (!m_ActiveScene || !Project::GetActive()) { err = "no scene/project"; return false; }
            std::filesystem::path dir = a.size() > 1 ? std::filesystem::path(a[1]) : std::filesystem::path("Assets/Materials");
            if (dir.is_relative()) dir = Project::GetActiveProjectDirectory() / dir;
            int created = 0;
            const int baked = MeshRendererMaterial::BakeInstances(*m_ActiveScene, dir, &created);
            CQ_CORE_INFO("material_bake: {} renderers, {} new material files in {}", baked, created, dir.string());
            return true;
        });
        // idle_hold <on|off|expect_held <min frames>>: the Scene view's idle hold (the scene is not drawn again while nothing changes)
        Automation::RegisterCommand("idle_hold", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ViewportPanel) { err = "idle_hold <on|off|expect_held <min>>"; return false; }
            if (a[1] == "on" || a[1] == "off") { m_ViewportPanel->SetIdleHold(a[1] == "on"); return true; }
            if (a[1] == "expect_held" && a.size() >= 3)
            {
                const uint64_t held = m_ViewportPanel->GetIdleHeldFrames(), need = (uint64_t)std::stoull(a[2]);
                if (held < need) { err = "held frames " + std::to_string(held) + " < " + a[2]; return false; }
                return true;
            }
            err = "idle_hold <on|off|expect_held <min>>";
            return false;
        });
        Automation::RegisterCommand("view_option", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ViewportPanel) { err = "view_option <grid|gizmos|skybox|fog|shadows|post|sprites|realtime> <on|off>"; return false; }
            bool on = a[2] != "off" && a[2] != "0";
            auto& o = m_ViewportPanel->GetViewOptions();
            if (a[1] == "grid") o.Grid = on;
            else if (a[1] == "gizmos") o.Gizmos = on;
            else if (a[1] == "skybox") o.Skybox = on;
            else if (a[1] == "fog") o.Fog = on;
            else if (a[1] == "shadows") o.Shadows = on;
            else if (a[1] == "post") o.PostEffects = on;
            else if (a[1] == "sprites") o.Sprites2D = on;
            else if (a[1] == "ui") o.UI = on;
            else if (a[1] == "screen_ui") o.ScreenUIInScene = on;
            else if (a[1] == "colliders") o.Colliders = on;
            else if (a[1] == "all_colliders") o.AllColliders = on;
            else if (a[1] == "realtime") o.Realtime = on;
            else { err = "unknown view option " + a[1]; return false; }
            return true;
        });
        // game_aspect expect <ratio | WxH> [tol]: the aspect ratio of the resolution the game is drawn at and of the image shown on
        // screen in the Game view (244); if "1920x1080" is given the resolution is expected exactly too
        Automation::RegisterCommand("game_aspect", [this](const Args& a, std::string& err) {
            if (!m_GamePanel) { err = "no Game panel"; return false; }
            const glm::vec2 r = m_GamePanel->GetRenderSize(), d = m_GamePanel->GetDisplaySize();
            const float ra = r.y > 0 ? r.x / r.y : 0.0f, da = d.y > 0 ? d.x / d.y : 0.0f;
            char line[200];
            std::snprintf(line, sizeof(line), "game: render %dx%d (%.4f), shown %.0fx%.0f (%.4f), preset '%s'", (int)r.x, (int)r.y, ra, d.x, d.y, da,
                          GameViewSettings::Get().Current().Name.c_str());
            Automation::Report(line);
            if (a.size() > 2 && a[1] == "expect")
            {
                const std::string& w = a[2];
                const float tol = a.size() > 3 ? (float)std::atof(a[3].c_str()) : 0.01f;
                float want = 0.0f;
                const size_t x = w.find_first_of("x:/");
                if (x != std::string::npos)
                {
                    const float ww = (float)std::atof(w.substr(0, x).c_str()), wh = (float)std::atof(w.substr(x + 1).c_str());
                    want = wh > 0 ? ww / wh : 0.0f;
                    if (w[x] == 'x' && ((int)r.x != (int)ww || (int)r.y != (int)wh)) { err = std::string("render size differs: ") + line; return false; }
                }
                else
                    want = (float)std::atof(w.c_str());
                if (std::abs(ra - want) > tol * want || std::abs(da - want) > tol * want + 2.0f / std::max(d.y, 1.0f) * want)
                {
                    err = std::string("aspect differs: ") + line;
                    return false;
                }
            }
            return true;
        });
        Automation::RegisterCommand("resolution", [](const Args& a, std::string& err) {
            auto& gv = GameViewSettings::Get();
            if (a.size() < 2) { err = "resolution <preset index>"; return false; }
            int idx = std::atoi(a[1].c_str());
            if (idx < 0 || idx >= (int)gv.Presets.size()) { err = "preset index out of range"; return false; }
            gv.Selected = idx;
            return true;
        });
        Automation::RegisterCommand("expect_selected", [](const Args& a, std::string& err) {
            Entity e = EditorState::Get().GetSelectedEntity();
            std::string name = (e && e.HasComponent<TagComponent>()) ? e.GetComponent<TagComponent>().Tag : std::string("<none>");
            std::string want = a.size() > 1 ? a[1] : std::string("<none>");
            if (name != want) { err = "selected '" + name + "' expected '" + want + "'"; return false; }
            return true;
        });
        Automation::RegisterCommand("pause", [this](const Args&, std::string&) { OnPauseButtonPressed(); return true; });
        // timeline create <entity> | select <entity> | add_track <type> [bindEntity] | key <track> <time> | clip <track> <start> <dur> [asset]
        //          | signal <track> <time> <method> | property <track> <component> <field> | preview <time> | stop_preview | expect_tracks <n>
        //          | expect_keys <track> <n> | undo | redo
        // signal reaction <receiver> <path.cqsignal> <method> [target|self] [argument] | send <receiver> <path.cqsignal> [expected reaction count]
        Automation::RegisterCommand("signal", [this, findByName](const Args& a, std::string& err) {
            if (a.size() < 4 || !m_ActiveScene) { err = "signal reaction|send <entity> <path.cqsignal> ..."; return false; }
            Entity e = findByName(a[2]);
            if (!e) { err = "no entity " + a[2]; return false; }
            if (a[1] == "reaction" && a.size() > 4)
            {
                auto& rc = e.HasComponent<SignalReceiverComponent>() ? e.GetComponent<SignalReceiverComponent>() : e.AddComponent<SignalReceiverComponent>();
                SignalReaction r;
                r.Signal = a[3];
                r.Method = a[4];
                if (a.size() > 5 && a[5] != "self")
                {
                    Entity target = findByName(a[5]);
                    if (!target) { err = "no entity " + a[5]; return false; }
                    r.Target = (uint64_t)target.GetComponent<IDComponent>().ID;
                }
                if (a.size() > 6) r.Argument = a[6];
                rc.Reactions.push_back(r);
                return true;
            }
            if (a[1] == "send")
            {
                const int n = SignalAssets::Send(*m_ActiveScene, (uint32_t)(entt::entity)e, a[3]);
                Automation::Report("SIGNAL reactions=" + std::to_string(n));
                if (a.size() > 4 && n != std::atoi(a[4].c_str())) { err = "reactions " + std::to_string(n); return false; }
                return true;
            }
            err = "unknown signal command";
            return false;
        });
        Automation::RegisterCommand("animation", [this, findByName](const Args& a, std::string& err) {
            // animation open | create <object> | select_clip <path> | add_property <path|.> <Component|Transform> <Field> | key <curve|-1> <t>
            //   | event <t> <method> [text] | time <t> | preview on|off | record on|off | play on|off | view dopesheet|curves
            //   | expect_curves <n> | expect_keys <curve> <n> | expect_key <curve> <i> <t> [x y z w] | expect_events <n>
            //   | expect_event <i> <t> <method> | expect_clip <name> | expect_length <s> | expect_state preview|record|none
            //   | expect_value <object> <Component|Transform> <Field> <x> [y z w] | poses <file>
            if (a.size() < 2 || !m_AnimationWindow) { err = "animation <open|create|select_clip|add_property|key|event|time|preview|record|play|view|expect_*>"; return false; }
            auto& w = *m_AnimationWindow;
            const std::string& sub = a[1];
            auto on = [&](size_t i) { return a.size() > i && (a[i] == "on" || a[i] == "1" || a[i] == "true"); };
            auto approx = [](float x, float y, float tol) { return std::abs(x - y) <= tol * std::max(1.0f, std::abs(y)); };
            if (sub == "open")
            {
                m_ShowAnimation = true;
                m_PendingFocusWindow = "###AnimationWindow";
                Automation::WaitFrames(2);
                return true;
            }
            if (sub == "create" && a.size() > 2)
            {
                Entity e = findByName(a[2]);
                if (!e) { err = "no entity " + a[2]; return false; }
                m_ShowAnimation = true;
                SelectEntityEverywhere(e);
                return w.CreateClip(e, &err);
            }
            // poses <file>: a line for every character with an Animation component: its name, its state and a hash of its bones
            if (sub == "poses" && a.size() > 2)
            {
                std::ofstream out(a[2]);
                size_t count = 0;
                for (auto h : m_ActiveScene->m_Registry.view<AnimationComponent>())
                {
                    const auto& ac = m_ActiveScene->m_Registry.get<AnimationComponent>(h);
                    if (ac.BoneMatricesGPU.empty())
                        continue;
                    const std::string_view bones((const char*)ac.BoneMatricesGPU.data(), ac.BoneMatricesGPU.size() * sizeof(ac.BoneMatricesGPU[0]));
                    out << m_ActiveScene->m_Registry.get<TagComponent>(h).Tag << ' ' << ac.CurrentStateName << ' ' << ac.CurrentTime << ' ' << std::hash<std::string_view>()(bones) << '\n';
                    ++count;
                }
                if (!count) { err = "no character has a pose"; return false; }
                Automation::Report("ANIMATION " + std::to_string(count) + " poses written");
                return true;
            }
            if (sub == "select_clip" && a.size() > 2) return w.SelectClip(a[2], &err);
            if (sub == "add_property" && a.size() > 4) return w.AddProperty(a[2] == "." ? std::string() : a[2], a[3], a[4], &err);
            if (sub == "key" && a.size() > 3) return w.AddKeyAt(std::stoi(a[2]), std::stof(a[3]), &err);
            if (sub == "event" && a.size() > 3) return w.AddEventAt(std::stof(a[2]), a[3], a.size() > 4 ? a[4] : std::string(), &err);
            if (sub == "time" && a.size() > 2) { w.SetTime(std::stof(a[2])); Automation::WaitFrames(2); return true; }
            if (sub == "preview" && a.size() > 2) { w.SetPreviewing(on(2)); Automation::WaitFrames(2); return true; }
            if (sub == "record" && a.size() > 2) { w.SetRecording(on(2)); Automation::WaitFrames(2); return true; }
            if (sub == "play" && a.size() > 2) { w.SetPlaying(on(2)); return true; }
            if (sub == "view" && a.size() > 2) { w.SetCurvesView(a[2] == "curves"); Automation::WaitFrames(2); return true; }
            // box <curve|-1> <t0> <t1>: a real mouse drag from t1 to t0 on a dopesheet row (box selection)
            if (sub == "box" && a.size() > 4)
            {
                ImVec2 p0, p1;
                if (!w.LanePoint(std::stoi(a[2]), std::stof(a[4]), p0) || !w.LanePoint(std::stoi(a[2]), std::stof(a[3]), p1)) { err = "row not visible"; return false; }
                Automation::QueueMouseDrag(p0.x, p0.y - 3.0f, p1.x, p1.y + 3.0f, 12, 0);
                return true;
            }
            const PropertyClip& clip = w.GetClip();
            if (sub == "expect_curves" && a.size() > 2)
            {
                if ((int)clip.Curves.size() != std::stoi(a[2])) { err = "clip has " + std::to_string(clip.Curves.size()) + " curves"; return false; }
                return true;
            }
            if (sub == "expect_keys" && a.size() > 3)
            {
                const int c = std::stoi(a[2]);
                if (c < 0 || c >= (int)clip.Curves.size()) { err = "no curve " + a[2]; return false; }
                const int n = (int)clip.Curves[(size_t)c].Channel.Keys.size();
                if (n != std::stoi(a[3])) { err = "curve " + a[2] + " has " + std::to_string(n) + " keys"; return false; }
                return true;
            }
            if (sub == "expect_key" && a.size() > 4)
            {
                const int c = std::stoi(a[2]), i = std::stoi(a[3]);
                if (c < 0 || c >= (int)clip.Curves.size() || i < 0 || i >= (int)clip.Curves[(size_t)c].Channel.Keys.size()) { err = "no key " + a[2] + "/" + a[3]; return false; }
                const TimelineKey& k = clip.Curves[(size_t)c].Channel.Keys[(size_t)i];
                const float half = 0.5f / std::max(1.0f, clip.FrameRate);
                if (std::abs(k.Time - std::stof(a[4])) > half) { err = "key time " + std::to_string(k.Time); return false; }
                for (size_t j = 5; j < a.size() && j < 9; ++j)
                    if (!approx(k.Value[(int)(j - 5)], std::stof(a[j]), 2e-3f))
                    {
                        err = "key value[" + std::to_string(j - 5) + "] = " + std::to_string(k.Value[(int)(j - 5)]);
                        return false;
                    }
                return true;
            }
            if (sub == "expect_events" && a.size() > 2)
            {
                if ((int)clip.Events.size() != std::stoi(a[2])) { err = "clip has " + std::to_string(clip.Events.size()) + " events"; return false; }
                return true;
            }
            if (sub == "expect_event" && a.size() > 4)
            {
                const int i = std::stoi(a[2]);
                if (i < 0 || i >= (int)clip.Events.size()) { err = "no event " + a[2]; return false; }
                const auto& e = clip.Events[(size_t)i];
                const float half = 0.5f / std::max(1.0f, clip.FrameRate);
                if (std::abs(e.Time - std::stof(a[3])) > half || e.Function != a[4])
                {
                    err = "event " + a[2] + " is " + e.Function + " at " + std::to_string(e.Time);
                    return false;
                }
                return true;
            }
            if (sub == "expect_clip" && a.size() > 2)
            {
                const std::string stem = std::filesystem::path(w.GetClipPath()).stem().string();
                if (stem != a[2]) { err = "clip is '" + stem + "'"; return false; }
                return true;
            }
            if (sub == "expect_length" && a.size() > 2)
            {
                if (!approx(clip.Length, std::stof(a[2]), 1e-3f)) { err = "length " + std::to_string(clip.Length); return false; }
                return true;
            }
            if (sub == "expect_state" && a.size() > 2)
            {
                const std::string state = w.IsRecording() ? "record" : w.IsPreviewing() ? "preview" : "none";
                if (state != a[2]) { err = "state is " + state; return false; }
                return true;
            }
            if (sub == "expect_value" && a.size() > 5)
            {
                Entity e = findByName(a[2]);
                if (!e) { err = "no entity " + a[2]; return false; }
                glm::vec4 v(0.0f);
                if (!PropertyClips::ReadValue(e, a[3], a[4], v)) { err = "no property " + a[3] + "." + a[4]; return false; }
                for (size_t j = 5; j < a.size() && j < 9; ++j)
                    if (!approx(v[(int)(j - 5)], std::stof(a[j]), 2e-3f))
                    {
                        err = a[4] + "[" + std::to_string(j - 5) + "] = " + std::to_string(v[(int)(j - 5)]);
                        return false;
                    }
                return true;
            }
            err = "unknown animation command " + sub;
            return false;
        });
        Automation::RegisterCommand("timeline", [this, findByName](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_TimelinePanel) { err = "timeline <create|select|add_track|key|clip|signal|property|preview|stop_preview|expect_tracks|expect_keys|undo|redo>"; return false; }
            const std::string& sub = a[1];
            auto& tl = *m_TimelinePanel;
            if ((sub == "create" || sub == "select") && a.size() > 2)
            {
                Entity e = findByName(a[2]);
                if (!e) { err = "no entity " + a[2]; return false; }
                m_ShowTimeline = true;
                if (sub == "create") return tl.CreateTimelineFor(e, &err);
                if (!tl.SelectDirector(e)) { err = a[2] + " has no Playable Director"; return false; }
                return true;
            }
            // expect_bound <director> <entity>: one of the Director's track bindings resolves to the entity with that name in this
            // scene (199: UI Widget elements are set up with their IDs in the file at game start, the bindings in the scene do not
            // break)
            if (sub == "expect_bound" && a.size() > 3)
            {
                Entity d = findByName(a[2]);
                if (!d || !d.HasComponent<PlayableDirectorComponent>()) { err = a[2] + " has no Playable Director"; return false; }
                const size_t n = d.GetComponent<PlayableDirectorComponent>().Bindings.size();
                for (size_t i = 0; i < n; ++i)
                    if (Entity b = TimelineSystem::ResolveBinding(*m_ActiveScene, d, i); b && b.GetComponent<TagComponent>().Tag == a[3])
                    {
                        Automation::Report("TIMELINE " + a[2] + " binds " + a[3]);
                        return true;
                    }
                err = a[2] + " has no binding that resolves to " + a[3];
                return false;
            }
            if (sub == "add_track" && a.size() > 2)
            {
                for (int i = 0; i < (int)TimelineTrackType::Count; ++i)
                    if (a[2] == TimelineAsset::TrackTypeName((TimelineTrackType)i))
                        return tl.AddTrack((TimelineTrackType)i, a.size() > 3 ? a[3] : std::string(), &err);
                err = "unknown track type " + a[2];
                return false;
            }
            if (sub == "key" && a.size() > 3) return tl.AddKeyAt(std::stoi(a[2]), std::stof(a[3]), &err);
            if (sub == "clip" && a.size() > 4) return tl.AddClipAt(std::stoi(a[2]), std::stof(a[3]), std::stof(a[4]), a.size() > 5 ? a[5] : std::string(), &err);
            if (sub == "signal" && a.size() > 4) return tl.AddMarkerAt(std::stoi(a[2]), std::stof(a[3]), a[4], &err);
            if (sub == "property" && a.size() > 4) return tl.SetPropertyTarget(std::stoi(a[2]), a[3], a[4], &err);
            if (sub == "preview" && a.size() > 2) { tl.SetPreviewTime(std::stod(a[2])); Automation::WaitFrames(2); return true; }
            if (sub == "stop_preview") { tl.StopPreview(); Automation::WaitFrames(1); return true; }
            if (sub == "undo") { tl.Undo(); return true; }
            if (sub == "redo") { tl.Redo(); return true; }
            auto asset = tl.GetAsset();
            if (!asset) { err = "no timeline selected"; return false; }
            if (sub == "expect_tracks" && a.size() > 2)
            {
                if ((int)asset->Tracks.size() != std::stoi(a[2])) { err = std::to_string(asset->Tracks.size()) + " tracks"; return false; }
                return true;
            }
            if (sub == "expect_keys" && a.size() > 3)
            {
                const int ti = std::stoi(a[2]);
                if (ti < 0 || ti >= (int)asset->Tracks.size()) { err = "no such track"; return false; }
                size_t n = 0;
                for (const auto& ch : asset->Tracks[(size_t)ti].Channels)
                    n = std::max(n, ch.Keys.size());
                if ((int)n != std::stoi(a[3])) { err = std::to_string(n) + " keys"; return false; }
                return true;
            }
            err = "unknown timeline command " + sub;
            return false;
        });
        // build open | add_scene <path> | clear_scenes | output <dir> | platform <name|host> | start [run] | all (every ready platform) |
        //     results | expect_done | expect_success | report
        Automation::RegisterCommand("build", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_BuildSettingsPanel) { err = "build <open|add_scene|clear_scenes|output|platform|start|all|results|expect_done|expect_success|report>"; return false; }
            auto project = Project::GetActive();
            const std::string& sub = a[1];
            if (sub == "open") { m_ShowBuildSettings = true; m_PendingFocusWindow = "###BuildSettings"; Automation::WaitFrames(2); return true; }
            if (!project) { err = "no project"; return false; }
            auto& build = project->GetConfig().Build;
            if (sub == "clear_scenes") { build.Scenes.clear(); return true; }
            if (sub == "add_scene" && a.size() > 2) { build.Scenes.push_back({ a[2], true }); return true; }
            if (sub == "output" && a.size() > 2) { build.OutputDirectory = a[2]; return true; }
            // android_app_bundle on|off: Player Settings > Android > Build App Bundle (47)
            if (sub == "android_app_bundle" && a.size() > 2 && project)
            {
                project->GetConfig().Player.Android.AppBundle = a[2] == "on";
                return true;
            }
            if (sub == "platform" && a.size() > 2)
            {
                // build platform <Linux|Windows|macOS|Android|Android Automotive|host>
                std::string name = a[2];
                for (size_t i = 3; i < a.size(); ++i)
                    name += " " + a[i];
                project->GetConfig().TargetPlatform = name == "host" ? std::string() : name;
                return true;
            }
            if (sub == "all")
            {
                // build all: all platforms whose module is ready (Build All Ready Platforms)
                if (!m_BuildSettingsPanel->StartBuildAll(&err)) return false;
                m_ShowBuildSettings = true;
                return true;
            }
            if (sub == "results")
            {
                for (const auto& [platform, r] : BuildPipeline::Get().GetAllResults())
                    Automation::Report("BUILD_ALL " + platform + " " + (r.Success ? "ok" : "failed") + " exe=" + r.Executable.string() + " " + r.Error);
                return true;
            }
            if (sub == "start")
            {
                const bool run = a.size() > 2 && a[2] == "run";
                if (!m_BuildSettingsPanel->StartBuild(run, &err)) return false;
                m_ShowBuildSettings = true;
                return true;
            }
            auto& pipeline = BuildPipeline::Get();
            if (sub == "expect_done")
            {
                if (pipeline.IsRunning() || !pipeline.HasResult()) { err = "building: " + pipeline.GetStep(); return false; }
                return true;
            }
            if (sub == "expect_success" || sub == "report")
            {
                if (!pipeline.HasResult()) { err = "no build result"; return false; }
                const BuildReport r = pipeline.GetResult();
                char buf[512];
                std::snprintf(buf, sizeof(buf), "BUILD %s files=%zu bytes=%llu time=%.2fs exe=%s %s", r.Success ? "ok" : "failed", r.Files,
                              (unsigned long long)r.Bytes, r.Seconds, r.Executable.string().c_str(), r.Error.c_str());
                Automation::Report(buf);
                if (sub == "expect_success" && !r.Success) { err = r.Error; return false; }
                return true;
            }
            // expect_log <text>: does it appear in the build log (e.g. the ready player module was used,
            // 47)
            if (sub == "expect_log" && a.size() > 2)
            {
                for (const auto& line : pipeline.GetLog())
                    if (line.find(a[2]) != std::string::npos)
                        return true;
                err = "build log has no '" + a[2] + "'";
                return false;
            }
            err = "unknown build command " + sub;
            return false;
        });
        // net host|server [port] | client <addr> [port] | stop | expect_connected | expect_mode <m> | expect_clients <n> |
        //     expect_objects <n> | expect_position <owner> <x|y|z> <above|below> <v> | expect_var <owner> <name> <equals|above|below> <v> |
        //     spawn <prefab> x y z [owner] | report
        Automation::RegisterCommand("net", [this](const Args& a, std::string& err) {
            auto& s = Net::NetworkSession::Get();
            if (a.size() < 2) { err = "net <host|server|client|stop|expect_*|spawn|report>"; return false; }
            const std::string& sub = a[1];
            Scene* scene = m_ActiveScene.get();
            if (sub == "host" || sub == "server")
            {
                if (EditorState::Get().IsEditing()) { err = "press play first"; return false; }
                const int port = a.size() > 2 ? std::stoi(a[2]) : 7777;
                if (!s.StartServer(scene, (uint16_t)port, sub == "host")) { err = s.GetLastError(); return false; }
                return true;
            }
            if (sub == "client" && a.size() > 2)
            {
                if (EditorState::Get().IsEditing()) { err = "press play first"; return false; }
                const int port = a.size() > 3 ? std::stoi(a[3]) : 7777;
                if (!s.StartClient(scene, a[2], (uint16_t)port)) { err = s.GetLastError(); return false; }
                return true;
            }
            if (sub == "stop") { s.Shutdown(); return true; }
            // With wait_until: if the server is not open yet the connection is retried; succeeds
            // once connected
            if (sub == "connect_retry" && a.size() > 2)
            {
                if (EditorState::Get().IsEditing()) { err = "press play first"; return false; }
                if (s.IsConnected() && s.GetMode() == Net::NetMode::Client) return true;
                if (s.GetMode() == Net::NetMode::Offline)
                    s.StartClient(scene, a[2], (uint16_t)(a.size() > 3 ? std::stoi(a[3]) : 7777));
                err = s.GetStatusText();
                return false;
            }
            if (sub == "expect_connected")
            {
                if (!s.IsConnected()) { err = "not connected: " + s.GetStatusText(); return false; }
                Automation::Report("NET " + s.GetStatusText());
                return true;
            }
            if (sub == "expect_mode" && a.size() > 2)
            {
                static const char* names[] = { "offline", "server", "host", "client" };
                const std::string cur = names[(int)s.GetMode()];
                if (cur != a[2]) { err = "mode is " + cur; return false; }
                return true;
            }
            if (sub == "expect_clients" && a.size() > 2)
            {
                const size_t n = (size_t)std::stoul(a[2]);
                if (s.GetClients().size() != n) { err = std::to_string(s.GetClients().size()) + " clients"; return false; }
                return true;
            }
            if (sub == "expect_objects" && a.size() > 2)
            {
                const size_t n = (size_t)std::stoul(a[2]);
                if (s.GetObjectCount() != n) { err = std::to_string(s.GetObjectCount()) + " network objects"; return false; }
                return true;
            }
            // A network object by owner (player): the first matching dynamic object
            auto findOwned = [&](uint32_t owner) -> Entity {
                if (!scene) return {};
                auto view = scene->m_Registry.view<NetworkObjectComponent>();
                for (auto e : view)
                {
                    const auto& no = view.get<NetworkObjectComponent>(e);
                    if (no.Spawned && no.OwnerClientId == owner && !no.Prefab.empty())
                        return Entity{ e, scene };
                }
                return {};
            };
            auto compare = [&](double value, const std::string& op, double target) {
                if (op == "above") return value > target;
                if (op == "below") return value < target;
                return std::abs(value - target) < 1e-4;
            };
            if (sub == "expect_position" && a.size() > 5)
            {
                Entity e = findOwned((uint32_t)std::stoul(a[2]));
                if (!e) { err = "no object owned by client " + a[2]; return false; }
                const glm::vec3 p = glm::vec3(e.GetComponent<TransformComponent>().WorldTransform[3]);
                const int axis = a[3] == "x" ? 0 : a[3] == "y" ? 1 : 2;
                Automation::Report("NETPOS owner " + a[2] + " " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z));
                if (!compare(p[axis], a[4], std::stod(a[5]))) { err = a[3] + "=" + std::to_string(p[axis]); return false; }
                return true;
            }
            if (sub == "expect_var" && a.size() > 5)
            {
                Entity e = findOwned((uint32_t)std::stoul(a[2]));
                if (!e) { err = "no object owned by client " + a[2]; return false; }
                Net::NetValue v;
                if (!s.GetVar((uint32_t)(entt::entity)e, a[3], v)) { err = "variable " + a[3] + " not set"; return false; }
                Automation::Report("NETVAR owner " + a[2] + " " + a[3] + " = " + (v.Kind == Net::NetValue::Type::String ? v.Text : std::to_string(v.Number)));
                if (!compare(v.Number, a[4], std::stod(a[5]))) { err = a[3] + "=" + std::to_string(v.Number); return false; }
                return true;
            }
            if (sub == "spawn" && a.size() > 5)
            {
                const uint32_t owner = a.size() > 6 ? (uint32_t)std::stoul(a[6]) : 0;
                if (s.Spawn(a[2], { std::stof(a[3]), std::stof(a[4]), std::stof(a[5]) }, owner) == UINT32_MAX) { err = s.GetLastError(); return false; }
                return true;
            }
            if (sub == "report")
            {
                const auto& st = s.GetStats();
                char buf[256];
                std::snprintf(buf, sizeof(buf), "NET %s objects=%zu clients=%zu sent=%llu recv=%llu rtt=%.1f", s.GetStatusText().c_str(), s.GetObjectCount(),
                              s.GetClients().size(), (unsigned long long)st.BytesSent, (unsigned long long)st.BytesReceived, st.RTTMs);
                Automation::Report(buf);
                return true;
            }
            err = "unknown net command " + sub;
            return false;
        });
        // profiler open|close|record on|off|view hierarchy|timeline|gpu|select latest|<offset>|expect_frames <n>|
        //          expect_sample <name>|expect_gpu|expect_category <name> <minMs>|export <path>|report
        // docs_dump <folder>: write the live registries as JSON for the documentation generator (Tools/Docs/gen_docs.py reads them)
        Automation::RegisterCommand("docs_dump", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "docs_dump <dir>"; return false; }
            const std::filesystem::path dir = a[1];
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            auto esc = [](const std::string& s) {
                std::string o;
                for (char ch : s)
                {
                    switch (ch)
                    {
                        case '"': o += "\\\""; break;
                        case '\\': o += "\\\\"; break;
                        case '\n': o += "\\n"; break;
                        case '\t': o += "\\t"; break;
                        default:
                            if ((unsigned char)ch < 0x20) o += ' ';
                            else o += ch;
                    }
                }
                return "\"" + o + "\"";
            };
            static const char* kinds[] = { "Bool", "Int", "Float", "Angle", "Vec2", "Vec3", "Vec4", "Color3", "Color4", "String", "Enum", "EntityRef", "LayerMask",
                                           "Asset", "Vec2List", "Vec3List" };
            // The Create menu (Hierarchy "+", GameObject menu): every entry with its menu path (Docs/Reference/CreateMenu.md)
            {
                std::ofstream out(dir / "create_menu.json");
                out << "[\n";
                bool first = true;
                for (const auto& path : HierarchyPanel::SearchCreateEntries(""))
                {
                    out << (first ? "" : ",\n") << esc(path);
                    first = false;
                }
                out << "\n]\n";
            }
            // Components (the default values from an empty entity in a temporary scene)
            {
                auto scene = std::make_shared<Scene>();
                std::ofstream out(dir / "components.json");
                out << "[\n";
                bool first = true;
                for (auto& info : ComponentRegistry::All())
                {
                    Entity e = scene->CreateEntity("DocsProbe");
                    void* comp = nullptr;
                    if (info.Add && info.Get)
                    {
                        if (!(info.Has && info.Has(e)))
                            info.Add(e);
                        comp = info.Get(e);
                    }
                    out << (first ? "" : ",\n") << "{\"name\":" << esc(info.Name) << ",\"type\":" << esc(info.TypeName) << ",\"script\":" << esc(info.ScriptName)
                        << ",\"category\":" << esc(info.Category) << ",\"description\":" << esc(info.Description) << ",\"addMenu\":" << (info.AllowInAddMenu ? "true" : "false")
                        << ",\"requires\":[";
                    for (size_t i = 0; i < info.Requires.size(); ++i)
                        out << (i ? "," : "") << esc(info.Requires[i]);
                    out << "],\"fields\":[";
                    for (size_t i = 0; i < info.Fields.size(); ++i)
                    {
                        const auto& f = info.Fields[i];
                        const int k = (int)f.Kind;
                        out << (i ? "," : "") << "{\"name\":" << esc(f.Name) << ",\"label\":" << esc(f.Label) << ",\"kind\":" << esc(k >= 0 && k < 16 ? kinds[k] : "?")
                            << ",\"tooltip\":" << esc(f.Tooltip) << ",\"header\":" << esc(f.Header) << ",\"default\":"
                            << esc(comp && f.Kind != FieldKind::Vec2List && f.Kind != FieldKind::Vec3List ? ComponentRegistry::FieldToString(f, comp) : std::string()) << ",\"options\":[";
                        for (size_t j = 0; j < f.Options.size(); ++j)
                            out << (j ? "," : "") << esc(f.Options[j]);
                        out << "]}";
                    }
                    out << "]}";
                    first = false;
                    scene->DestroyEntity(e);
                }
                out << "\n]\n";
            }
            // Console variables and commands
            {
                std::ofstream out(dir / "console.json");
                out << "{\"variables\":[\n";
                bool first = true;
                for (const auto& name : ConsoleSystem::GetVariableNames())
                    if (ConsoleVariable* v = ConsoleSystem::FindVariable(name))
                    {
                        out << (first ? "" : ",\n") << "{\"name\":" << esc(v->Name) << ",\"description\":" << esc(v->Description) << ",\"value\":" << esc(v->Get ? v->Get() : "")
                            << "}";
                        first = false;
                    }
                out << "\n],\"commands\":[\n";
                first = true;
                for (const auto& name : ConsoleSystem::GetCommandNames())
                {
                    out << (first ? "" : ",\n") << "{\"name\":" << esc(name) << ",\"description\":" << esc(ConsoleSystem::GetCommandDescription(name)) << "}";
                    first = false;
                }
                out << "\n]}\n";
            }
            // The script API (nativebridge)
            {
                std::ofstream out(dir / "natives.json");
                out << "[\n";
                bool first = true;
                for (const auto& [name, d] : Scripting::GetNativeDocs())
                {
                    out << (first ? "" : ",\n") << "{\"name\":" << esc(name) << ",\"signature\":" << esc(d.Signature) << ",\"description\":" << esc(d.Description)
                        << ",\"category\":" << esc(d.Category) << "}";
                    first = false;
                }
                out << "\n]\n";
            }
            // Automation commands
            {
                std::ofstream out(dir / "automation.json");
                out << "[";
                bool first = true;
                for (const auto& name : Automation::GetCommandNames())
                {
                    out << (first ? "" : ",") << esc(name);
                    first = false;
                }
                out << "]\n";
            }
            Automation::Report("DOCS dumped to " + dir.string());
            return true;
        });
        // render_stats [shadow_max <n> | shadow_meshes <0|1> | plain <0|1> | uniforms]: the render counters of the last drawn view (without opening the profiler window; does not close the screenshot).
        // shadow_max: fails with more shadow draw calls (objects with the same mesh go in one call per cascade). plain: fails unless no object (0) / at least
        // one object (1) was drawn with a short surface program (PBRPlain.cqsh). shadow_meshes: the same for the shadow copies of the meshes (ShadowMesh.h)
        Automation::RegisterCommand("render_stats", [](const Args& a, std::string& err) {
            const RendererStats& rs = Renderer::GetStats();
            char buf[256];
            std::snprintf(buf, sizeof(buf), "RENDER draws=%u meshes=%u culled=%u shadowDraws=%u tris=%u transparent=%u plain=%u shadowMeshes=%u shadowCascades=%u reused=%u",
                          rs.DrawCalls, rs.MeshCount, rs.CulledObjects, rs.ShadowDrawCalls, rs.Triangles, rs.TransparentDraws, rs.PlainSurfaceDraws, rs.ShadowMeshDraws, rs.ShadowCascades,
                          rs.ShadowCascadesKept);
            Automation::Report(buf);
            // uniforms (with r.UniformCache 2): values were left out, and the driver held each of them
            if (a.size() > 1 && a[1] == "uniforms")
            {
                uint64_t leftOut = 0, wrong = 0;
                OpenGLShader::GetValueChecks(leftOut, wrong);
                Automation::Report("UNIFORMS left out " + std::to_string(leftOut) + ", wrong " + std::to_string(wrong));
                if (!leftOut || wrong)
                {
                    err = std::to_string(wrong) + " of " + std::to_string(leftOut) + " values left out were not in the program";
                    return false;
                }
            }
            if (a.size() > 2 && a[1] == "shadow_meshes" && (rs.ShadowMeshDraws > 0) != (a[2] == "1"))
            {
                err = std::to_string(rs.ShadowMeshDraws) + " shadow draws from a shadow copy (" + (a[2] == "1" ? "some" : "none") + " expected)";
                return false;
            }
            if (a.size() > 2 && a[1] == "plain" && (rs.PlainSurfaceDraws > 0) != (a[2] == "1"))
            {
                err = std::to_string(rs.PlainSurfaceDraws) + " objects were drawn with a short surface program (" + (a[2] == "1" ? "some" : "none") + " expected)";
                return false;
            }
            // shadow_reused <least> [<most>]: how many cascades of the sun's shadow map were not drawn again in the last frame
            if (a.size() > 2 && a[1] == "shadow_reused" && (rs.ShadowCascadesKept < (uint32_t)std::stoul(a[2]) || (a.size() > 3 && rs.ShadowCascadesKept > (uint32_t)std::stoul(a[3]))))
            {
                err = std::to_string(rs.ShadowCascadesKept) + " of " + std::to_string(rs.ShadowCascades) + " shadow cascades were reused (" + a[2] + (a.size() > 3 ? " to " + a[3] : " or more") + " expected)";
                return false;
            }
            if (a.size() > 2 && a[1] == "shadow_max" && (rs.ShadowDrawCalls == 0 || rs.ShadowDrawCalls > (uint32_t)std::stoul(a[2])))
            {
                err = std::to_string(rs.ShadowDrawCalls) + " shadow draw calls (1 to " + a[2] + " expected)";
                return false;
            }
            return true;
        });
        Automation::RegisterCommand("profiler", [this](const Args& a, std::string& err) {
            using namespace Profiling;
            if (a.size() < 2 || !m_ProfilerPanel) { err = "profiler <open|close|record|view|select|expect_frames|expect_sample|expect_gpu|expect_category|export|report>"; return false; }
            const std::string& sub = a[1];
            const auto& frames = FrameProfiler::GetFrames();
            if (sub == "open") { m_ShowProfiler = true; m_PendingFocusWindow = "###Profiler"; Automation::WaitFrames(2); return true; }
            if (sub == "close") { m_ShowProfiler = false; Automation::WaitFrames(2); return true; }
            if (sub == "record" && a.size() > 2) { m_ProfilerPanel->SetRecordEnabled(a[2] == "on"); return true; }
            if (sub == "view" && a.size() > 2)
            {
                m_ProfilerPanel->SetView(a[2] == "timeline" ? ProfilerPanel::View::Timeline : a[2] == "gpu" ? ProfilerPanel::View::GPU : ProfilerPanel::View::Hierarchy);
                Automation::WaitFrames(2);
                return true;
            }
            if (sub == "select" && a.size() > 2)
            {
                if (a[2] == "latest") { m_ProfilerPanel->SelectLatest(); return true; }
                // an offset backward from the newest frame
                long off = std::stol(a[2]);
                if (frames.empty() || off < 0 || off >= (long)frames.size()) { err = "no such frame"; return false; }
                return m_ProfilerPanel->SelectFrame(frames[frames.size() - 1 - (size_t)off].Index);
            }
            if (sub == "expect_frames" && a.size() > 2)
            {
                size_t n = (size_t)std::stoul(a[2]);
                Automation::Report("PROFILER frames=" + std::to_string(frames.size()));
                if (frames.size() < n) { err = "only " + std::to_string(frames.size()) + " frames recorded"; return false; }
                return true;
            }
            // Search for a sample by name in the last few frames (the game state may not be the
            // same every frame)
            if (sub == "expect_sample" && a.size() > 2)
            {
                const size_t look = std::min<size_t>(frames.size(), 30);
                for (size_t i = 0; i < look; ++i)
                {
                    const auto& f = frames[frames.size() - 1 - i];
                    for (const auto& s : f.Samples)
                        if (a[2] == s.Name)
                        {
                            Automation::Report("PROFILER sample " + a[2] + " " + std::to_string((double)s.DurationNs / 1.0e6) + " ms (frame " + std::to_string(f.Index) + ")");
                            return true;
                        }
                }
                err = "sample '" + a[2] + "' not found in the last " + std::to_string(look) + " frames";
                return false;
            }
            // This name is not in the last 10 frames at all (checks like a hidden view not being
            // drawn)
            if (sub == "expect_no_sample" && a.size() > 2)
            {
                const size_t look = std::min<size_t>(frames.size(), 10);
                if (look == 0) { err = "no frames recorded"; return false; }
                for (size_t i = 0; i < look; ++i)
                {
                    const auto& f = frames[frames.size() - 1 - i];
                    for (const auto& smp : f.Samples)
                        if (a[2] == smp.Name)
                        {
                            err = "sample '" + a[2] + "' present (frame " + std::to_string(f.Index) + ")";
                            return false;
                        }
                }
                Automation::Report("PROFILER no sample " + a[2] + " in the last " + std::to_string(look) + " frames");
                return true;
            }
            if (sub == "expect_gpu")
            {
                for (auto it = frames.rbegin(); it != frames.rend(); ++it)
                    if (it->GPUMs >= 0.0)
                    {
                        std::string passes;
                        for (const auto& g : it->GPUSamples)
                            passes += std::string(" ") + g.Name + "=" + std::to_string(g.DurationMs);
                        Automation::Report("PROFILER gpu frame " + std::to_string(it->Index) + " " + std::to_string(it->GPUMs) + " ms" + passes);
                        return true;
                    }
                err = "no GPU timings resolved";
                return false;
            }
            if (sub == "expect_category" && a.size() > 3)
            {
                const float minMs = std::stof(a[3]);
                for (size_t c = 0; c < (size_t)Category::Count; ++c)
                {
                    if (a[2] != FrameProfiler::CategoryName((Category)c))
                        continue;
                    float best = 0.0f;
                    for (size_t i = 0; i < std::min<size_t>(frames.size(), 30); ++i)
                        best = std::max(best, frames[frames.size() - 1 - i].CategoryMs[c]);
                    Automation::Report("PROFILER category " + a[2] + " max " + std::to_string(best) + " ms");
                    if (best < minMs) { err = a[2] + " below " + a[3] + " ms"; return false; }
                    return true;
                }
                err = "unknown category " + a[2];
                return false;
            }
            if (sub == "export" && a.size() > 2)
            {
                if (!FrameProfiler::ExportChromeTrace(a[2])) { err = "export failed"; return false; }
                return true;
            }
            if (sub == "report")
            {
                if (frames.empty()) { err = "no frames"; return false; }
                const auto& f = frames.back();
                char buf[320];
                const RendererStats& rs = Renderer::GetStats();
                std::snprintf(buf, sizeof(buf), "PROFILER frame %llu cpu=%.2fms gpu=%.2fms samples=%zu draws=%.0f tris=%.0f meshes=%u culled=%u shadowDraws=%u",
                              (unsigned long long)f.Index, f.CPUMs, f.GPUMs, f.Samples.size(), f.Counters[(size_t)Counter::DrawCalls], f.Counters[(size_t)Counter::Triangles],
                              rs.MeshCount, rs.CulledObjects, rs.ShadowDrawCalls);
                Automation::Report(buf);
                return true;
            }
            err = "unknown profiler command " + sub;
            return false;
        });
        Automation::RegisterCommand("stop", [this](const Args&, std::string&) { OnStopButtonPressed(); return true; });
        // localization pot <path> [minimum entries]: generate a translation template (Project Settings >
        // Localization > Generate POT)
        Automation::RegisterCommand("localization", [](const Args& a, std::string& err) {
            if (a.size() > 2 && a[1] == "pot")
            {
                const int n = Localization::GeneratePOT(a[2]);
                Automation::Report("LOCALIZATION pot " + std::to_string(n) + " strings");
                if (n < 0) { err = "could not write " + a[2]; return false; }
                if (a.size() > 3 && n < std::stoi(a[3])) { err = "only " + std::to_string(n) + " strings"; return false; }
                return true;
            }
            err = "localization pot <path> [min strings]";
            return false;
        });
        // content_drop <path...>: a drop from the file manager (the same path as the operating
        // system event)
        Automation::RegisterCommand("content_drop", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ContentBrowserPanel) { err = "content_drop <path...>"; return false; }
            m_ContentBrowserPanel->QueueDroppedFiles(std::vector<std::string>(a.begin() + 1, a.end()));
            Automation::WaitFrames(2);
            return true;
        });
        // expect_state edit|play|pause: the play state
        Automation::RegisterCommand("expect_state", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "expect_state edit|play|pause"; return false; }
            auto& st = EditorState::Get();
            const char* now = st.IsEditing() ? "edit" : st.IsPaused() ? "pause" : "play";
            Automation::Report(std::string("STATE ") + now);
            if (a[1] != now) { err = std::string("state is ") + now; return false; }
            return true;
        });
        // expect_tool select|move|rotate|scale|rect|transform: the active tool of the ribbon's Tools group
        Automation::RegisterCommand("expect_tool", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ViewportPanel) { err = "expect_tool select|move|rotate|scale|rect|transform"; return false; }
            const int g = m_ViewportPanel->GetGizmoType();
            const char* now = g == -1 ? "select" : g == ImGuizmo::TRANSLATE ? "move" : g == ImGuizmo::ROTATE ? "rotate" : g == ImGuizmo::SCALE ? "scale" : g == ViewportPanel::kGizmoRect ? "rect" : "transform";
            Automation::Report(std::string("TOOL ") + now);
            if (a[1] != now) { err = std::string("the tool is ") + now; return false; }
            return true;
        });
        // expect_gizmo_space global|local: the gizmo orientation (ribbon Snap & Space button, shortcut X)
        Automation::RegisterCommand("expect_gizmo_space", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "expect_gizmo_space global|local"; return false; }
            const char* now = EditorState::Get().GetGizmoMode() == GizmoMode::World ? "global" : "local";
            Automation::Report(std::string("GIZMO SPACE ") + now);
            if (a[1] != now) { err = std::string("gizmo space is ") + now; return false; }
            return true;
        });
        // window_float <name> <x> <y> <w> <h>: undocks the panel; window_size <name> <w> <h>: resizes the floating window
        Automation::RegisterCommand("window_float", [](const Args& a, std::string& err) {
            if (a.size() < 6) { err = "window_float <name> <x> <y> <w> <h>"; return false; }
            ImGuiWindow* w = nullptr;
            for (ImGuiWindow* c : GImGui->Windows)
                if (!std::strchr(c->Name, '/') && std::strncmp(c->Name, a[1].c_str(), a[1].size()) == 0) { w = c; break; }
            if (!w) { err = "no window " + a[1]; return false; }
            ImGui::DockContextQueueUndockWindow(GImGui, w);
            ImGui::SetWindowPos(w, ImVec2(std::stof(a[2]), std::stof(a[3])));
            ImGui::SetWindowSize(w, ImVec2(std::stof(a[4]), std::stof(a[5])));
            Automation::WaitFrames(3);
            return true;
        });
        // viewport_shown | game_shown <frames> <mean condition, e.g. >60> [u0 v0 u1 v1]: over the next N frames the RGB mean of the scene
        // / game image shown ON SCREEN (the panel image + what is drawn over it; the default inner region 0.2-0.8) must satisfy the
        // condition. It catches a dark area / empty frame being shown when the size changes (238)
        auto shownCheck = [](const Args& a, std::string& err, std::function<const glm::vec2*()> bounds, const char* name) {
            if (a.size() < 3 || a[2].size() < 2 || (a[2][0] != '>' && a[2][0] != '<')) { err = std::string(name) + " <frames> <>v|<v> [u0 v0 u1 v1]"; return false; }
            const int frames = std::stoi(a[1]);
            const bool greater = a[2][0] == '>';
            const float limit = std::stof(a[2].substr(1));
            float u0 = 0.2f, v0 = 0.2f, u1 = 0.8f, v1 = 0.8f;
            if (a.size() >= 7) { u0 = std::stof(a[3]); v0 = std::stof(a[4]); u1 = std::stof(a[5]); v1 = std::stof(a[6]); }
            Automation::AddFrameCheck(std::string(name) + " " + a[2], frames, [=](uint32_t fbw, uint32_t fbh, std::string& e) {
                const glm::vec2* b = bounds();
                if (!b || b[1].x <= b[0].x || b[1].y <= b[0].y) { e = "no image"; return false; }
                const ImGuiIO& io = ImGui::GetIO();
                const ImVec2 origin = ImGui::GetMainViewport()->Pos;
                const float sx = io.DisplayFramebufferScale.x, sy = io.DisplayFramebufferScale.y;
                auto px = [&](float x) { return (int)std::lround((x - origin.x) * sx); };
                auto py = [&](float y) { return (int)std::lround((y - origin.y) * sy); };
                const float w = b[1].x - b[0].x, h = b[1].y - b[0].y;
                int x0 = std::clamp(px(b[0].x + w * u0), 0, (int)fbw - 1), x1 = std::clamp(px(b[0].x + w * u1), 0, (int)fbw - 1);
                int y0 = std::clamp(py(b[0].y + h * v0), 0, (int)fbh - 1), y1 = std::clamp(py(b[0].y + h * v1), 0, (int)fbh - 1);
                std::vector<uint8_t> rgba;
                const int rw = std::max(1, x1 - x0), rh = std::max(1, y1 - y0);
                Automation::ReadBackbufferRegion(x0, (int)fbh - (y0 + rh), rw, rh, rgba);
                double sum = 0.0;
                for (size_t i = 0; i < rgba.size(); i += 4)
                    sum += (rgba[i] + rgba[i + 1] + rgba[i + 2]) / 3.0;
                const double mean = sum / std::max<size_t>(1, rgba.size() / 4);
                if (greater ? mean > limit : mean < limit)
                    return true;
                e = "shown mean is " + std::to_string(mean);
                return false;
            });
            return true;
        };
        Automation::RegisterCommand("viewport_shown", [this, shownCheck](const Args& a, std::string& err) {
            return shownCheck(a, err, [this]() -> const glm::vec2* { return m_ViewportPanel ? m_ViewportPanel->GetViewportBounds() : nullptr; }, "viewport_shown");
        });
        Automation::RegisterCommand("game_shown", [this, shownCheck](const Args& a, std::string& err) {
            return shownCheck(a, err, [this]() -> const glm::vec2* { return m_GamePanel ? m_GamePanel->GetImageBounds() : nullptr; }, "game_shown");
        });
        // content_thumbnail_top <asset> <r> <g> <b> [tolerance]: is the mean colour (0-255) of the rows of this asset's thumbnail visible
        // at the very top of the card in the Content Browser close to the expected colour (278: when the same photo was dropped a second
        // time the thumbnail was upside down)
        Automation::RegisterCommand("content_thumbnail_top", [this](const Args& a, std::string& err) {
            if (a.size() < 5 || !m_ContentBrowserPanel) { err = "content_thumbnail_top <asset> <r> <g> <b> [tolerance]"; return false; }
            float rgb[3] = { 0.0f, 0.0f, 0.0f };
            if (!m_ContentBrowserPanel->ThumbnailTopColor(AssetUI::Resolve(a[1]), rgb)) { err = "no thumbnail for " + a[1]; return false; }
            const float tol = a.size() > 5 ? std::stof(a[5]) : 40.0f;
            char buf[160];
            std::snprintf(buf, sizeof(buf), "THUMBNAIL_TOP %s %.0f %.0f %.0f", a[1].c_str(), rgb[0], rgb[1], rgb[2]);
            Automation::Report(buf);
            for (int c = 0; c < 3; ++c)
                if (std::abs(rgb[c] - std::stof(a[2 + c])) > tol) { err = std::string("thumbnail top is ") + buf; return false; }
            return true;
        });
        // close_prompt on|off: the unsaved change question also comes when the window closes in automation (the 283
        // test); window_close: like pressing the window's close button (Application::Close, the layers may postpone
        // the close)
        Automation::RegisterCommand("close_prompt", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "close_prompt on|off"; return false; }
            m_AutomationClosePrompt = a[1] == "on";
            return true;
        });
        // open_project <project folder>: File > Open Project (303) — the shutdown flow and the restart request with the new project. It
        // checks that Prefab Mode closed in the same frame and that the requested command is this project (the rest of the script does
        // not run once the process exits)
        Automation::RegisterCommand("open_project", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "open_project <project dir>"; return false; }
            RequestProjectSwitch(a[1]);
            if (m_PrefabStage.Active) { err = "Prefab Mode is still open"; return false; }
            const auto& cmd = Application::GetRelaunch();
            if (cmd.size() != 2 || std::filesystem::path(cmd[1]) != std::filesystem::path(a[1])) { err = "no restart with the project was requested"; return false; }
            Automation::Report("RELAUNCH " + cmd[0] + " " + cmd[1]);
            return true;
        });
        Automation::RegisterCommand("window_close", [](const Args&, std::string&) {
            Application::Get().Close(false);
            return true;
        });
        // viewport_depth <u> <v> mark | expect_same | expect_diff [tolerance]: the Viewport's scene depth (which TAA uses in reprojection) at this
        // point; mark stores it, expect_same checks whether it is the same as the stored one (274: a semi-transparent UI dim must not overwrite the
        // depth of the scene behind it)
        Automation::RegisterCommand("viewport_depth", [this](const Args& a, std::string& err) {
            static float s_Marked = -1.0f;
            if (a.size() < 4 || !m_ViewportPanel) { err = "viewport_depth <u> <v> mark|expect_same|expect_diff [tolerance]"; return false; }
            PostProcessStack& stack = m_ViewportPanel->GetPostProcessStack();
            const uint32_t tex = stack.GetSceneDepthTexture();
            const int w = (int)stack.GetWidth(), h = (int)stack.GetHeight();
            if (!tex || w <= 0 || h <= 0) { err = "no scene depth"; return false; }
            const int x = std::clamp((int)(std::stof(a[1]) * (float)w), 0, w - 1), y = std::clamp((int)(std::stof(a[2]) * (float)h), 0, h - 1);
            float depth = 0.0f;
            glGetTextureSubImage(tex, 0, x, y, 0, 1, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, sizeof(float), &depth);
            depth = SceneDepth::FromStored(depth);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "VIEWPORT_DEPTH %.6f", depth);
            Automation::Report(buf);
            if (a[3] == "mark") { s_Marked = depth; return true; }
            const float tol = a.size() > 4 ? std::stof(a[4]) : 1e-4f;
            if (s_Marked < 0.0f) { err = "nothing marked"; return false; }
            const bool same = std::abs(depth - s_Marked) <= tol;
            if (a[3] == "expect_diff" ? same : !same) { err = std::string(buf) + (same ? " equals" : " differs from") + " marked " + std::to_string(s_Marked); return false; }
            return true;
        });
        // viewport_selected_saturation <frames> <>v|<v> [u0 v0 u1 v1]: over the next N frames, while an object is selected, the mean
        // colour saturation (max(r,g,b) - min(r,g,b)) of the Viewport region shown ON SCREEN must satisfy the condition. It checks that
        // a dropped photo shows in the same frame as its gizmo (277: the gizmo showed for a frame without the photo, over the grey grid)
        Automation::RegisterCommand("viewport_selected_saturation", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || a[2].size() < 2 || (a[2][0] != '>' && a[2][0] != '<')) { err = "viewport_selected_saturation <frames> <>v|<v> [u0 v0 u1 v1]"; return false; }
            const int frames = std::stoi(a[1]);
            const bool greater = a[2][0] == '>';
            const float limit = std::stof(a[2].substr(1));
            float u0 = 0.35f, v0 = 0.25f, u1 = 0.65f, v1 = 0.75f;
            if (a.size() >= 7) { u0 = std::stof(a[3]); v0 = std::stof(a[4]); u1 = std::stof(a[5]); v1 = std::stof(a[6]); }
            Automation::AddFrameCheck("viewport_selected_saturation " + a[2], frames, [=, this](uint32_t fbw, uint32_t fbh, std::string& e) {
                if (!EditorState::Get().HasSelection())
                    return true;
                const glm::vec2* b = m_ViewportPanel ? m_ViewportPanel->GetViewportBounds() : nullptr;
                if (!b || b[1].x <= b[0].x || b[1].y <= b[0].y) { e = "no image"; return false; }
                const ImGuiIO& io = ImGui::GetIO();
                const ImVec2 origin = ImGui::GetMainViewport()->Pos;
                const float sx = io.DisplayFramebufferScale.x, sy = io.DisplayFramebufferScale.y;
                const float w = b[1].x - b[0].x, h = b[1].y - b[0].y;
                const int x0 = std::clamp((int)std::lround((b[0].x + w * u0 - origin.x) * sx), 0, (int)fbw - 1);
                const int x1 = std::clamp((int)std::lround((b[0].x + w * u1 - origin.x) * sx), 0, (int)fbw - 1);
                const int y0 = std::clamp((int)std::lround((b[0].y + h * v0 - origin.y) * sy), 0, (int)fbh - 1);
                const int y1 = std::clamp((int)std::lround((b[0].y + h * v1 - origin.y) * sy), 0, (int)fbh - 1);
                const int rw = std::max(1, x1 - x0), rh = std::max(1, y1 - y0);
                std::vector<uint8_t> rgba;
                Automation::ReadBackbufferRegion(x0, (int)fbh - (y0 + rh), rw, rh, rgba);
                double sum = 0.0;
                for (size_t i = 0; i < rgba.size(); i += 4)
                    sum += std::max({ rgba[i], rgba[i + 1], rgba[i + 2] }) - std::min({ rgba[i], rgba[i + 1], rgba[i + 2] });
                const double mean = sum / std::max<size_t>(1, rgba.size() / 4);
                if (greater ? mean > limit : mean < limit)
                    return true;
                e = "selected, viewport saturation is " + std::to_string(mean);
                return false;
            });
            return true;
        });
        // stats_ready: does the FPS number show in the Stats header (with wait_until: how many frames after startup it shows)
        // loading_screen [expect <minimum draw count>]: how many times the loading window was drawn while the project opened,
        // the last percentage (270)
        // Also: it was a separate splash window, had no title bar (buttons), the editor window was hidden while loading, and
        // is closed now
        Automation::RegisterCommand("loading_screen", [](const Args& a, std::string& err) {
            const int draws = LoadingScreen::DrawCount();
            Automation::Report("loading screen: drawn " + std::to_string(draws) + " times, last " + std::to_string((int)(LoadingScreen::LastFraction() * 100.0f)) + "%"
                               + ", splash window " + std::to_string(LoadingScreen::SplashWidth()) + "x" + std::to_string(LoadingScreen::SplashHeight())
                               + (LoadingScreen::SplashDecorated() ? " decorated" : " borderless") + (LoadingScreen::SplashOpen() ? ", still open" : ", closed")
                               + (LoadingScreen::MainVisibleWhileLoading() ? ", editor window visible while loading" : ", editor window hidden while loading"));
            if (a.size() > 2 && a[1] == "expect")
            {
                if (!LoadingScreen::HadSplashWindow()) { err = "no separate splash window"; return false; }
                if (LoadingScreen::SplashDecorated()) { err = "splash window has a title bar"; return false; }
                if (LoadingScreen::MainVisibleWhileLoading()) { err = "editor window was visible while loading"; return false; }
                if (LoadingScreen::SplashOpen()) { err = "splash window still open after the editor appeared"; return false; }
            }
            if (a.size() > 2 && a[1] == "expect" && draws < std::atoi(a[2].c_str())) { err = "loading screen drawn only " + std::to_string(draws) + " times"; return false; }
            if (a.size() > 2 && a[1] == "expect" && LoadingScreen::LastFraction() < 0.999f) { err = "loading screen did not reach 100%"; return false; }
            return true;
        });
        ModuleInstaller::RegisterAutomation();   // 47: Build Settings > Install module
        // uieditor open <canvas> | close | resolution <w> <h> | safe <0..2> | nav on|off | pick <x> <y> | expect_selected <name>
        //   | move <dx> <dy> | resize <handle 0..7> <dx> <dy> | add <type> [x y] | expect_rect <name> <x> <y> <w> <h> [tolerance]
        //   | expect_nav <name> <right|left|up|down> <target|none> | shot <png> | expect_open <0|1> (199)
        Automation::RegisterCommand("uieditor", [this, findByName](const Args& a, std::string& err) {
            if (!m_UIEditorPanel || a.size() < 2) { err = "uieditor <subcommand>"; return false; }
            auto& p = *m_UIEditorPanel;
            const std::string& c = a[1];
            auto num = [&](size_t i) { return i < a.size() ? (float)std::atof(a[i].c_str()) : 0.0f; };
            if (c == "open" && a.size() > 2)
            {
                Entity e = findByName(a[2]);
                if (!e || !p.Open(e)) { err = "cannot open " + a[2] + " in the UI Editor"; return false; }
                SelectEntityEverywhere(e);
                Automation::WaitFrames(3);
                return true;
            }
            if (c == "close") { p.Close(); return true; }
            // expect_binding <canvas> <ad> <bound|missing|wrongtype> | expect_bindings <canvas> <n> | debugger on|off | expect_events <n>
            if (c == "expect_binding" && a.size() > 4)
            {
                const auto list = BindWidgetsPanel::Scan(findByName(a[2]));
                for (const auto& b : list)
                    if (b.Name == a[3])
                    {
                        static const char* names[] = { "bound", "missing", "wrongtype" };
                        Automation::Report("UIEDITOR binding " + b.Name + " (" + b.Type + ") " + names[b.Status]);
                        if (a[4] != names[b.Status]) { err = b.Name + " is " + names[b.Status]; return false; }
                        return true;
                    }
                err = "no binding " + a[3] + " (" + std::to_string(list.size()) + " found)";
                return false;
            }
            if (c == "debugger" && a.size() > 2) { m_ShowUIDebugger = a[2] == "on"; return true; }
            if (c == "expect_events" && a.size() > 2)
            {
                Automation::Report("UIEDITOR debugger events " + std::to_string(m_UIDebuggerPanel.EventCount()) +
                                   (m_UIDebuggerPanel.Events().empty() ? std::string() : ": " + m_UIDebuggerPanel.Events().front()));
                if ((int)m_UIDebuggerPanel.EventCount() < std::atoi(a[2].c_str())) { err = "only " + std::to_string(m_UIDebuggerPanel.EventCount()) + " events"; return false; }
                return true;
            }
            // save_widget <canvas> <file>: turn the canvas into a widget file (an entity with a UI Widget component stays
            // in the scene)
            if (c == "save_widget" && a.size() > 3)
            {
                Entity canvas = findByName(a[2]);
                if (!canvas || !ConvertCanvasToWidget(canvas, a[3])) { err = "could not save " + a[2] + " as a UI widget"; return false; }
                return true;
            }
            if (c == "open_widget" && a.size() > 2)
            {
                std::filesystem::path wp(a[2]);
                if (wp.is_relative()) wp = Project::GetActiveProjectDirectory() / wp;
                if (!OpenWidget(wp)) { err = "cannot open " + a[2]; return false; }
                Automation::WaitFrames(3);
                return true;
            }
            // palette expect_category <ui|blueprint|shader|tiles> | category <name> | add <item> | expect_open <0|1>
            // (199)
            if (c == "palette" && a.size() > 3)
            {
                static const char* names[] = { "ui", "blueprint", "shader", "tiles" };
                if (a[2] == "expect_category")
                {
                    const int cat = Palette::GetCategory();
                    Automation::Report(std::string("UIEDITOR palette category ") + names[std::clamp(cat, 0, 3)]);
                    if (a[3] != names[std::clamp(cat, 0, 3)]) { err = std::string("palette shows ") + names[std::clamp(cat, 0, 3)]; return false; }
                    return true;
                }
                if (a[2] == "category")
                {
                    for (int i = 0; i < 4; ++i)
                        if (a[3] == names[i]) Palette::SetCategory(i);
                    return true;
                }
                if (a[2] == "add") { Palette::GetHooks().AddUI(a[3]); Palette::NoteUsed(a[3]); Automation::WaitFrames(2); return true; }
                if (a[2] == "expect_open")
                {
                    if (m_ShowTilePalette != (a[3] == "1")) { err = std::string("palette is ") + (m_ShowTilePalette ? "open" : "closed"); return false; }
                    return true;
                }
            }
            if (c == "new_canvas")
            {
                Entity canvas = UISystem::CreateCanvas(*m_ActiveScene, a.size() > 2 ? a[2] : "Canvas");
                if (!p.Open(canvas)) { err = "could not open the new canvas"; return false; }
                SelectEntityEverywhere(canvas);
                Automation::WaitFrames(3);
                return true;
            }
            if (c == "expect_open" && a.size() > 2)
            {
                if (p.IsOpen() != (a[2] == "1")) { err = std::string("UI Editor is ") + (p.IsOpen() ? "open" : "closed"); return false; }
                return true;
            }
            if (c == "resolution" && a.size() > 3) { p.SetResolution(std::atoi(a[2].c_str()), std::atoi(a[3].c_str())); Automation::WaitFrames(2); return true; }
            if (c == "safe" && a.size() > 2) { p.SetSafeZone(std::atoi(a[2].c_str())); return true; }
            if (c == "nav" && a.size() > 2) { p.SetShowNavigation(a[2] == "on"); return true; }
            if (c == "pick" && a.size() > 3)
            {
                p.Relayout();
                Entity e = p.PickForClick({ num(2), num(3) });
                if (!e)
                    e = p.GetCanvasEntity();   // empty space: the canvas is selected (as on the design surface)
                Automation::Report("UIEDITOR pick " + (e ? e.GetComponent<TagComponent>().Tag : std::string("(none)")));
                if (e) SelectEntityEverywhere(e);
                return true;
            }
            if (c == "expect_selected" && a.size() > 2)
            {
                Entity e = EditorState::Get().GetSelectedEntity();
                const std::string name = e ? e.GetComponent<TagComponent>().Tag : std::string("(none)");
                if (name != a[2]) { err = "selected " + name; return false; }
                return true;
            }
            if (c == "move" && a.size() > 3)
            {
                Entity e = EditorState::Get().GetSelectedEntity();
                auto before = e ? EntitySnapshotCommand::Capture(e) : nullptr;
                if (!p.MoveSelected({ num(2), num(3) })) { err = "nothing to move"; return false; }
                UndoRedoManager::Get().Execute(std::make_shared<EntitySnapshotCommand>(m_ActiveScene, (uint64_t)e.GetComponent<IDComponent>().ID, before,
                                                                                      EntitySnapshotCommand::Capture(e), "Move UI Element"));
                Automation::WaitFrames(2);
                return true;
            }
            if (c == "resize" && a.size() > 4)
            {
                if (!p.ResizeSelected(std::atoi(a[2].c_str()), { num(3), num(4) })) { err = "nothing to resize"; return false; }
                Automation::WaitFrames(2);
                return true;
            }
            if (c == "add" && a.size() > 2)
            {
                Entity e = a.size() > 4 ? p.AddElement(a[2], { num(3), num(4) }) : p.AddElement(a[2]);
                if (!e) { err = "could not add " + a[2]; return false; }
                Automation::WaitFrames(2);
                return true;
            }
            if (c == "expect_rect" && a.size() > 6)
            {
                Entity e = findByName(a[2]);
                if (!e || !e.HasComponent<RectTransformComponent>()) { err = "no UI element " + a[2]; return false; }
                p.Relayout();
                const glm::vec4 r = p.ElementRect(e);
                const float tol = a.size() > 7 ? num(7) : 2.0f;
                char buf[160];
                const auto& rtc = e.GetComponent<RectTransformComponent>();
                std::snprintf(buf, sizeof(buf), "UIEDITOR rect %s = %.1f %.1f %.1f %.1f (anchored %.1f %.1f, size %.1f %.1f)", a[2].c_str(), r.x, r.y, r.z, r.w,
                              rtc.AnchoredPosition.x, rtc.AnchoredPosition.y, rtc.SizeDelta.x, rtc.SizeDelta.y);
                Automation::Report(buf);
                if (std::fabs(r.x - num(3)) > tol || std::fabs(r.y - num(4)) > tol || std::fabs(r.z - num(5)) > tol || std::fabs(r.w - num(6)) > tol)
                {
                    err = buf;
                    return false;
                }
                return true;
            }
            // navmode <element> <automatic|horizontal|vertical|none|explicit> [up down left right target names, "-"
            // empty]
            if (c == "navmode" && a.size() > 3)
            {
                UISelectableState* s = UISystem::GetSelectableState(findByName(a[2]));
                if (!s) { err = a[2] + " is not selectable"; return false; }
                static const char* modes[] = { "automatic", "horizontal", "vertical", "none", "explicit" };
                for (int i = 0; i < 5; ++i)
                    if (a[3] == modes[i]) s->NavigationMode = i;
                uint64_t* targets[] = { &s->SelectOnUp, &s->SelectOnDown, &s->SelectOnLeft, &s->SelectOnRight };
                for (size_t i = 0; i < 4 && 4 + i < a.size(); ++i)
                {
                    Entity t = a[4 + i] == "-" ? Entity{} : findByName(a[4 + i]);
                    *targets[i] = t ? (uint64_t)t.GetComponent<IDComponent>().ID : 0;
                }
                return true;
            }
            if (c == "expect_nav" && a.size() > 4)
            {
                Entity e = findByName(a[2]);
                const glm::ivec2 dir = a[3] == "right" ? glm::ivec2(1, 0) : a[3] == "left" ? glm::ivec2(-1, 0) : a[3] == "up" ? glm::ivec2(0, 1) : glm::ivec2(0, -1);
                p.Relayout();
                Entity t = e ? UISystem::NavigationTarget(*m_ActiveScene, e, dir) : Entity{};
                const std::string got = t ? t.GetComponent<TagComponent>().Tag : std::string("none");
                Automation::Report("UIEDITOR nav " + a[2] + " " + a[3] + " -> " + got);
                if (got != a[4]) { err = "navigation goes to " + got; return false; }
                return true;
            }
            if (c == "shot" && a.size() > 2)
            {
                if (!p.SaveImage(a[2])) { err = "could not write " + a[2]; return false; }
                return true;
            }
            err = "unknown uieditor command " + c;
            return false;
        });
        AndroidSigning::RegisterAutomation();    // 47: the Android release key (Keystore Manager)
        // prefab_mode open <path> | close [discard] | autosave on|off | expect_active <0|1> | expect_saves <n> (218)
        Automation::RegisterCommand("prefab_mode", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "prefab_mode open <path> | close [discard] | autosave on|off | expect_active <0|1> | expect_saves <n> | expect_saves_max <n>"; return false; }
            if (a[1] == "open" && a.size() > 2)
            {
                std::filesystem::path p(a[2]);
                if (p.is_relative() && Project::GetActive()) p = Project::GetActiveProjectDirectory() / p;
                return OpenPrefabMode(p) || (err = "cannot open " + p.string(), false);
            }
            if (a[1] == "close") { ClosePrefabMode(!(a.size() > 2 && a[2] == "discard")); return true; }
            if (a[1] == "autosave" && a.size() > 2) { m_PrefabStage.AutoSave = a[2] == "on"; return true; }
            if (a[1] == "expect_active" && a.size() > 2)
            {
                const bool want = a[2] == "1";
                Automation::Report(std::string("prefab mode ") + (m_PrefabStage.Active ? "active" : "closed"));
                if (m_PrefabStage.Active != want) { err = std::string("prefab mode is ") + (m_PrefabStage.Active ? "active" : "closed"); return false; }
                return true;
            }
            if (a[1] == "expect_saves" && a.size() > 2)
            {
                Automation::Report("prefab mode saves " + std::to_string(m_PrefabStage.Saves));
                if (m_PrefabStage.Saves < std::atoi(a[2].c_str())) { err = "only " + std::to_string(m_PrefabStage.Saves) + " saves"; return false; }
                return true;
            }
            // expect_saves_max <n>: at most n saves (308: a widget / prefab file only opened and looked at must not be
            // rewritten)
            if (a[1] == "expect_saves_max" && a.size() > 2)
            {
                Automation::Report("prefab mode saves " + std::to_string(m_PrefabStage.Saves));
                if (m_PrefabStage.Saves > std::atoi(a[2].c_str())) { err = std::to_string(m_PrefabStage.Saves) + " saves"; return false; }
                return true;
            }
            err = "unknown prefab_mode command";
            return false;
        });
        // layout_settled: did the startup cover lift (259)
        Automation::RegisterCommand("layout_settled", [this](const Args&, std::string& err) {
            if (!m_StartupSettled) { err = "the editor layout has not settled yet"; return false; }
            Automation::Report("layout settled after " + std::to_string(m_StartupFrames) + " frames");
            return true;
        });
        // startup_reveal_matches <max % different>: are the first visible frame when the cover lifted and the current screen (every
        // 8th pixel, grey; a difference above 24 counts) the same: the first visible frame must match the settled layout (259)
        Automation::RegisterCommand("startup_reveal_matches", [](const Args& a, std::string& err) {
            if (StartupRevealSnapshot().empty()) { err = "no startup reveal snapshot (the cover never lifted under automation)"; return false; }
            const float maxPercent = a.size() > 1 ? std::stof(a[1]) : 3.0f;
            Automation::AddFrameCheck("startup reveal matches", 1, [maxPercent](uint32_t fbw, uint32_t fbh, std::string& e) {
                std::vector<uint8_t> now;
                int w = 0, h = 0;
                SnapshotBackbuffer(fbw, fbh, now, w, h);
                if (w != StartupRevealW() || h != StartupRevealH()) { e = "window size changed after the reveal"; return false; }
                size_t diff = 0;
                for (size_t i = 0; i < now.size(); ++i)
                    if (std::abs((int)now[i] - (int)StartupRevealSnapshot()[i]) > 24) ++diff;
                const float percent = 100.0f * (float)diff / (float)std::max<size_t>(1, now.size());
                Automation::Report("startup reveal differs in " + std::to_string(percent).substr(0, 5) + "% of the screen");
                if (percent > maxPercent) { e = "first shown frame differs from the settled layout in " + std::to_string(percent) + "%"; return false; }
                return true;
            });
            return true;
        });
        // window_focus <0|1|real> (319): imitates the window focus (GNOME's screenshot UI takes the focus on PrtSc; a focus loss while
        // playing releases the cursor lock). real: back to the real window state
        // ai_provider_selftest (267): tries the provider that runs with the user's own API key (the OpenAI-compatible mode) against a fake
        // server opened in the process: the model list, a streamed (SSE) answer, the key going in the Authorization header. It does not
        // touch the saved AI settings (AIManager is not used)
        Automation::RegisterCommand("ai_provider_selftest", [](const Args& a, std::string& err) {
            const uint16_t port = a.size() > 1 ? (uint16_t)std::atoi(a[1].c_str()) : (uint16_t)47898;
            auto server = std::make_shared<TCPSocket>();
            if (!server->Listen(port, 4, true)) { err = "mock server port busy"; return false; }
            auto sawKey = std::make_shared<std::atomic<int>>(0);
            std::thread([server, sawKey]() {
                for (int handled = 0; handled < 2;)
                {
                    const int fd = server->Accept();
                    if (fd < 0) continue;
                    TCPSocket::SetReceiveTimeout(fd, 5000);
                    std::string req;
                    uint8_t buf[4096];
                    size_t need = std::string::npos;
                    while (true)
                    {
                        const int n = server->Receive(buf, sizeof(buf), fd);
                        if (n <= 0) break;
                        req.append(reinterpret_cast<const char*>(buf), (size_t)n);
                        const size_t he = req.find("\r\n\r\n");
                        if (he != std::string::npos && need == std::string::npos)
                        {
                            const size_t cl = req.find("Content-Length: ");
                            need = he + 4 + (cl != std::string::npos && cl < he ? (size_t)std::atoi(req.c_str() + cl + 16) : 0);
                        }
                        if (need != std::string::npos && req.size() >= need) break;
                    }
                    if (req.find("Authorization: Bearer test-key-123\r\n") != std::string::npos)
                        sawKey->fetch_add(1);
                    std::string body, type = "application/json";
                    if (req.rfind("GET /v1/models", 0) == 0)
                        body = R"({"data":[{"id":"mock-chat-1"},{"id":"mock-chat-2"}]})";
                    else
                    {
                        type = "text/event-stream";
                        body = "data: {\"choices\":[{\"delta\":{\"content\":\"Hello \"}}]}\n\n"
                               "data: {\"choices\":[{\"delta\":{\"content\":\"from the \\\"mock\\\" server \\u00e7\"}}]}\n\n"
                               "data: [DONE]\n\n";
                    }
                    const std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) +
                                             "\r\nConnection: close\r\n\r\n" + body;
                    server->Send(reinterpret_cast<const uint8_t*>(resp.data()), resp.size(), fd);
                    TCPSocket::CloseFd(fd);
                    ++handled;
                }
                server->Close();
            }).detach();
            auto result = std::make_shared<std::future<std::string>>(std::async(std::launch::async, [port]() {
                AI::ApiKeyProvider provider(AI::ApiVendor::OpenAICompatible, "http://127.0.0.1:" + std::to_string(port) + "/v1");
                provider.Authenticate("test-key-123");
                std::string error;
                if (!provider.Verify(error))
                    return "verify failed: " + error;
                const auto models = provider.GetAvailableModels();
                std::string streamed;
                std::vector<AI::ChatMessage> msgs = { { "system", "be brief", "", "", "" }, { "user", "hi", "hi", "", "" } };
                const std::string reply = provider.SendChat(msgs, {}, [&](const std::string& c) { streamed += c; });
                return "models=" + std::to_string(models.size()) + " selected=" + provider.GetSelectedModel() + " reply=" + reply + " streamed=" + streamed;
            }));
            auto frames = std::make_shared<int>(0);
            Automation::AddFrameCheck("ai provider", 300, [result, frames, sawKey](uint32_t, uint32_t, std::string& e) {
                ++*frames;
                if (!result->valid()) return true;
                if (result->wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
                {
                    if (*frames >= 300) { e = "provider did not answer"; return false; }
                    return true;
                }
                const std::string r = result->get();
                Automation::Report("AI provider: " + r + " key_seen=" + std::to_string(sawKey->load()));
                const std::string want = "reply=Hello from the \"mock\" server \xc3\xa7 streamed=Hello from the \"mock\" server \xc3\xa7";
                if (r.find("models=2 selected=mock-chat-1 ") != 0 || r.find(want) == std::string::npos || sawKey->load() != 2)
                {
                    e = "provider answer is wrong";
                    return false;
                }
                return true;
            });
            return true;
        });
        // ai_claudecode_selftest <expected text> (267): runs the Claude Code provider with the claude program in PATH (a fake claude script
        // in the test; no real account is used) and checks the answer / that the session continues in the second turn
        Automation::RegisterCommand("ai_claudecode_selftest", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "ai_claudecode_selftest <expected text>"; return false; }
            const std::string expected = a[1];
            auto result = std::make_shared<std::future<std::string>>(std::async(std::launch::async, []() {
                AI::ClaudeCodeProvider provider;
                provider.SetSelectedModel("sonnet");
                std::string streamed;
                std::vector<AI::ChatMessage> msgs = { { "system", "ignored", "", "", "" }, { "user", "first question", "", "", "" } };
                const std::string first = provider.SendChat(msgs, {}, [&](const std::string& c) { streamed += c; });
                msgs.push_back({ "assistant", first, first, "", "" });
                msgs.push_back({ "user", "second question", "", "", "" });
                const std::string second = provider.SendChat(msgs, {}, nullptr);
                return "first=" + first + " | streamed=" + streamed + " | second=" + second;
            }));
            auto frames = std::make_shared<int>(0);
            Automation::AddFrameCheck("claude code provider", 300, [result, frames, expected](uint32_t, uint32_t, std::string& e) {
                ++*frames;
                if (!result->valid()) return true;
                if (result->wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
                {
                    if (*frames >= 300) { e = "provider did not answer"; return false; }
                    return true;
                }
                const std::string r = result->get();
                Automation::Report("Claude Code provider: " + r);
                if (r.find(expected) == std::string::npos) { e = "unexpected answer"; return false; }
                return true;
            });
            return true;
        });
        // mcp_selftest [port] (267): starts the editor's MCP server (127.0.0.1) and tries it with real HTTP requests: initialize, a
        // notification (202), tools/list, a wrong token (401), a foreign Origin (403), GET (405) and tools/call list_entities (runs on the
        // main thread in the active scene; the answer is awaited in the following frames)
        Automation::RegisterCommand("mcp_selftest", [](const Args& a, std::string& err) {
            const uint16_t port = a.size() > 1 ? (uint16_t)std::atoi(a[1].c_str()) : (uint16_t)47899;
            auto& mcp = AI::MCPServer::Get();
            const bool wasRunning = mcp.IsRunning();
            std::string startError;
            if (!wasRunning && !mcp.Start(port, startError)) { err = startError; return false; }
            const uint16_t usePort = mcp.GetPort();
            const std::string token = mcp.GetToken();
            auto request = [usePort](const std::string& method, const std::string& body, const std::string& headers) {
                std::pair<int, std::string> out{ 0, std::string() };
                TCPSocket sock;
                if (!sock.Connect("127.0.0.1", usePort))
                    return out;
                std::string req = method + " /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nAccept: application/json, text/event-stream\r\n" +
                                  headers + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
                sock.Send(reinterpret_cast<const uint8_t*>(req.data()), req.size());
                std::string resp;
                uint8_t buf[8192];
                for (int n; (n = sock.Receive(buf, sizeof(buf))) > 0;)
                    resp.append(reinterpret_cast<const char*>(buf), (size_t)n);
                sock.Close();
                if (resp.rfind("HTTP/1.1 ", 0) == 0)
                    out.first = std::atoi(resp.c_str() + 9);
                const size_t bodyAt = resp.find("\r\n\r\n");
                out.second = bodyAt == std::string::npos ? std::string() : resp.substr(bodyAt + 4);
                return out;
            };
            const std::string auth = "Authorization: Bearer " + token + "\r\n";
            std::string problems;
            auto expect = [&](const char* what, const std::pair<int, std::string>& r, int status, const char* needle) {
                const bool ok = r.first == status && (!needle || r.second.find(needle) != std::string::npos);
                Automation::Report(std::string("MCP ") + what + ": " + std::to_string(r.first) + (ok ? " ok" : " WRONG") + " " + r.second.substr(0, 160));
                if (!ok)
                    problems += std::string(problems.empty() ? "" : ", ") + what;
            };
            expect("initialize", request("POST", R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"selftest","version":"1"}}})", auth), 200, "\"protocolVersion\":\"2025-06-18\"");
            expect("initialized notification", request("POST", R"({"jsonrpc":"2.0","method":"notifications/initialized"})", auth), 202, nullptr);
            expect("tools/list", request("POST", R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})", auth), 200, "\"name\":\"list_entities\"");
            expect("wrong token", request("POST", R"({"jsonrpc":"2.0","id":3,"method":"ping"})", "Authorization: Bearer 0000\r\n"), 401, nullptr);
            expect("foreign origin", request("POST", R"({"jsonrpc":"2.0","id":4,"method":"ping"})", auth + "Origin: https://example.com\r\n"), 403, nullptr);
            expect("GET", request("GET", "", auth), 405, nullptr);
            expect("unknown method", request("POST", R"({"jsonrpc":"2.0","id":5,"method":"nope"})", auth), 200, "-32601");
            if (!problems.empty())
            {
                if (!wasRunning) mcp.Stop();
                err = "MCP self-test failed: " + problems;
                return false;
            }
            auto call = std::make_shared<std::future<std::pair<int, std::string>>>(std::async(std::launch::async, request, std::string("POST"),
                std::string(R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"list_entities","arguments":{}}})"), auth));
            auto frames = std::make_shared<int>(0);
            Automation::AddFrameCheck("mcp tools/call", 240, [call, frames, wasRunning](uint32_t, uint32_t, std::string& e) {
                ++*frames;
                if (!call->valid())
                    return true;
                if (call->wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
                {
                    if (*frames >= 240) { e = "tools/call did not return"; return false; }
                    return true;
                }
                const auto r = call->get();
                if (!wasRunning)
                    AI::MCPServer::Get().Stop();
                Automation::Report("MCP tools/call: " + std::to_string(r.first) + " " + r.second.substr(0, 200));
                if (r.first != 200 || r.second.find("\"content\"") == std::string::npos || r.second.find("\"isError\":false") == std::string::npos)
                {
                    e = "tools/call answer is wrong";
                    return false;
                }
                return true;
            });
            return true;
        });
        Automation::RegisterCommand("window_focus", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "window_focus <0|1|real>"; return false; }
            m_FocusOverride = a[1] == "real" ? -1 : (a[1] == "1" ? 1 : 0);
            // ImGui's GLFW back end passes the focus event on too (the keys are released)
            ImGui::GetIO().AddFocusEvent(m_FocusOverride != 0);
            return true;
        });
        Automation::RegisterCommand("stats_ready", [this](const Args&, std::string& err) {
            if (m_StatsPanel && m_StatsPanel->IsShowingFPS())
            {
                Automation::Report("STATS " + std::to_string(m_StatsPanel->GetShownFPS()) + " FPS");
                return true;
            }
            err = "Stats shows no FPS yet";
            return false;
        });
        // status_indicator send <entity> getall|activate|context|secondary|layout|menu [n] | expect <key> <value>: a request to the
        // tray icon's D-Bus service from a separate connection (a real round trip); expect with wait_until until the answer comes.
        // On macOS the NSStatusItem button / menu item is pressed with AppKit, and after getall the values (InStatusBar: the item
        // is really in the menu bar) are read again at every expect
        Automation::RegisterCommand("status_indicator", [this, findByName](const Args& a, std::string& err) {
            if (a.size() >= 4 && a[1] == "send")
            {
                Entity e = findByName(a[2]);
                if (!e || !m_ActiveScene) { err = "no entity " + a[2]; return false; }
                if (!StatusIndicators::ProbeSend(*m_ActiveScene, (uint32_t)e, a[3], a.size() > 4 ? std::stoi(a[4]) : 0)) { err = "send failed (no tray item yet?)"; return false; }
                return true;
            }
            if (a.size() >= 4 && a[1] == "expect")
            {
                std::string got;
                if (!StatusIndicators::ProbeValue(a[2], got)) { err = "no value for " + a[2] + " yet"; return false; }
                Automation::Report("TRAY " + a[2] + " = " + got);
                if (got != a[3]) { err = a[2] + " is '" + got + "'"; return false; }
                return true;
            }
            err = "status_indicator send <entity> <request> [n] | expect <key> <value>";
            return false;
        });
        // xr expect running | frames <n> | eye_lit <eye> <minimum brightness> | mark | turned <degrees>: the OpenXR session (with
        // Monado), the submitted frames, the eye image and the head pose turning (Monado simulation: SIMULATED_ROTATE=1)
        Automation::RegisterCommand("xr", [](const Args& a, std::string& err) {
            const OpenXR::Status& st = OpenXR::GetStatus();
            static glm::quat s_Mark(1.0f, 0.0f, 0.0f, 0.0f);
            const std::string what = a.size() >= 3 && a[1] == "expect" ? a[2] : a.size() >= 2 ? a[1] : std::string();
            const auto arg = [&](size_t i) { const size_t base = a.size() >= 3 && a[1] == "expect" ? 3 : 2; return a.size() > base + i ? a[base + i] : std::string(); };
            if (what == "running")
            {
                if (!st.Running) { err = "session not running (state " + std::to_string(st.SessionState) + ") " + st.Error; return false; }
                Automation::Report("XR " + st.Runtime + " | " + st.System + " | " + std::to_string(st.EyeWidth) + "x" + std::to_string(st.EyeHeight) +
                                   " | " + st.Binding + " | frames " + std::to_string(st.FramesSubmitted));
                return true;
            }
            if (what == "frames")
            {
                const uint64_t want = arg(0).empty() ? 1 : std::stoull(arg(0));
                if (st.FramesSubmitted < want) { err = "frames " + std::to_string(st.FramesSubmitted); return false; }
                Automation::Report("XR frames " + std::to_string(st.FramesSubmitted));
                return true;
            }
            if (what == "eye_lit")
            {
                glm::vec3 mean(0.0f);
                if (!OpenXR::ProbeEyeMean(arg(0).empty() ? 0 : std::stoi(arg(0)), mean)) { err = "no eye image"; return false; }
                const float lum = 0.2126f * mean.r + 0.7152f * mean.g + 0.0722f * mean.b;
                Automation::Report("XR eye mean " + std::to_string(mean.r) + " " + std::to_string(mean.g) + " " + std::to_string(mean.b));
                if (lum < (arg(1).empty() ? 0.01f : std::stof(arg(1)))) { err = "eye too dark " + std::to_string(lum); return false; }
                return true;
            }
            if (what == "mark" || what == "turned")
            {
                glm::vec3 p(0.0f);
                glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
                if (!OpenXR::HeadPose(p, q)) { err = "no head pose"; return false; }
                if (what == "mark") { s_Mark = q; return true; }
                const float deg = glm::degrees(2.0f * std::acos(std::clamp(std::abs(glm::dot(s_Mark, q)), 0.0f, 1.0f)));
                Automation::Report("XR head turned " + std::to_string(deg) + " deg, at " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z));
                if (deg < (arg(0).empty() ? 1.0f : std::stof(arg(0)))) { err = "head turned only " + std::to_string(deg); return false; }
                return true;
            }
            err = "xr expect running | frames <n> | eye_lit <eye> <lum> | mark | turned <deg>";
            return false;
        });
        Automation::RegisterCommand("window_size", [](const Args& a, std::string& err) {
            if (a.size() < 4) { err = "window_size <name> <w> <h>"; return false; }
            for (ImGuiWindow* c : GImGui->Windows)
                if (!std::strchr(c->Name, '/') && std::strncmp(c->Name, a[1].c_str(), a[1].size()) == 0)
                {
                    ImGui::SetWindowSize(c, ImVec2(std::stof(a[2]), std::stof(a[3])));
                    return true;
                }
            err = "no window " + a[1];
            return false;
        });
        // wait_until <frames> view_size <Game|Viewport> <w> <h>: the application window gets as much larger or smaller as the picture of that view is off (pixels).
        // What a test measures on lines a pixel wide depends on where they fall between the pixels: the same window size gave other pictures on Windows and Linux
        // (the start-up window is 11 pixels higher there and the panels keep their share of it)
        Automation::RegisterCommand("view_size", [this](const Args& a, std::string& err) {
            static int s_Next = 0;   // the frame from which the last change of the window has reached the panels
            if (a.size() < 4) { err = "view_size <Game|Viewport> <w> <h>"; return false; }
            const bool game = a[1] == "Game";
            if (game ? !m_GamePanel : !m_ViewportPanel) { err = "no such view: " + a[1]; return false; }
            const glm::ivec2 now = glm::ivec2(game ? m_GamePanel->GetViewportSize() : m_ViewportPanel->GetViewportSize());
            const glm::ivec2 off = glm::ivec2(std::stoi(a[2]), std::stoi(a[3])) - now;
            if (off == glm::ivec2(0)) { Automation::Report("VIEW SIZE " + a[1] + " " + std::to_string(now.x) + " x " + std::to_string(now.y)); return true; }
            err = a[1] + " is " + std::to_string(now.x) + " x " + std::to_string(now.y);
            const int frame = ImGui::GetFrameCount();
            if (frame < s_Next && s_Next - frame <= 10) return false;
            s_Next = frame + 10;
            auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
            if (glfwGetWindowAttrib(window, GLFW_MAXIMIZED)) { glfwRestoreWindow(window); return false; }
            int w = 0, h = 0;
            glfwGetWindowSize(window, &w, &h);
            glfwSetWindowSize(window, w + off.x, h + off.y);
            return false;
        });
        // viewport_camera mark | expect_moved <minimum distance>: did the scene view camera move
        Automation::RegisterCommand("viewport_camera", [this](const Args& a, std::string& err) {
            static glm::vec3 s_Mark(0.0f);
            if (a.size() < 2 || !m_ViewportPanel) { err = "viewport_camera mark|expect_moved <distance>"; return false; }
            const glm::vec3 p = m_ViewportPanel->GetEditorCamera().GetPosition();
            if (a[1] == "mark") { s_Mark = p; return true; }
            if (a[1] == "expect_moved" && a.size() > 2)
            {
                const float d = glm::distance(p, s_Mark);
                Automation::Report("VIEWPORT CAMERA moved " + std::to_string(d));
                if (d < std::stof(a[2])) { err = "moved only " + std::to_string(d); return false; }
                return true;
            }
            err = "unknown viewport_camera command";
            return false;
        });
        Automation::RegisterCommand("focus", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "focus <window name>"; return false; }
            m_PendingFocusWindow = a[1];
            Automation::WaitFrames(2);
            return true;
        });
        Automation::RegisterCommand("panel", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "panel <name> [on|off]"; return false; }
            std::string n = a[1];
            bool on = a.size() < 3 || (a[2] != "off" && a[2] != "0");
            std::string lower = n;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            if (lower == "animator") { if (m_AnimatorPanel) m_AnimatorPanel->SetOpen(on); return true; }
            if (lower == "codeeditor" || lower == "code editor") { if (m_CodeEditorPanel) m_CodeEditorPanel->GetIsOpen() = on; return true; }
            if (lower == "visualscript" || lower == "visual script") { if (m_VisualScriptPanel) m_VisualScriptPanel->GetIsOpen() = on; return true; }
            bool* flag = FindPanelVisibilityFlag(n);
            if (!flag) { err = "unknown panel '" + n + "'"; return false; }
            *flag = on;
            Automation::WaitFrames(2);
            return true;
        });
        // 306: shader_graph new | close: creates a new Shader Graph asset and opens it in the Shader Graph editor (as the
        // material's "Open Shader Graph" button does) or closes the editor
        Automation::RegisterCommand("shader_graph", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "shader_graph new|close"; return false; }
            if (a[1] == "new")
            {
                if (!m_ContentBrowserPanel || !m_ShaderEditorPanel) { err = "no content browser / shader editor"; return false; }
                const std::filesystem::path path = m_ContentBrowserPanel->CreateAssetOfKind("shadergraph");
                if (path.empty()) { err = "could not create a shader graph"; return false; }
                m_ShowShaderGraph = true;
                m_ShaderEditorPanel->SetMaterialAsset(path.string());
                m_PendingFocusWindow = "Shader Graph Editor";
                Automation::WaitFrames(2);
                return true;
            }
            if (a[1] == "close") { m_ShowShaderGraph = false; Automation::WaitFrames(2); return true; }
            err = "shader_graph new|close";
            return false;
        });
        // 306: expect_tab_front <window> <0|1>: is the window's tab the front (visible) tab in its pane (windows with a "###" ID are
        // written with the name itself: "#" starts a comment in an automation line, e.g. TilePalette, Terrain)
        // tab_watch start <window> <frames> | tab_watch expect: in none of the following frames may the window stay behind (380: when
        // leaving a maximised game the Viewport tab showed for a frame)
        Automation::RegisterCommand("tab_watch", [this](const Args& a, std::string& err) {
            if (a.size() >= 4 && a[1] == "start")
            {
                m_TabWatchWindow = a[2];
                m_TabWatchFrames = std::max(1, std::atoi(a[3].c_str()));
                m_TabWatchBad = 0;
                return true;
            }
            if (a.size() >= 2 && a[1] == "expect")
            {
                Automation::Report("TAB_WATCH " + m_TabWatchWindow + " behind in " + std::to_string(m_TabWatchBad) + " frames");
                if (m_TabWatchBad > 0) { err = m_TabWatchWindow + " was behind another tab in " + std::to_string(m_TabWatchBad) + " frames"; return false; }
                return true;
            }
            err = "tab_watch start <window> <frames> | tab_watch expect";
            return false;
        });
        Automation::RegisterCommand("expect_tab_front", [](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "expect_tab_front <window> <0|1>"; return false; }
            ImGuiWindow* w = ImGui::FindWindowByName(a[1].c_str());
            if (!w)
                w = ImGui::FindWindowByName(("###" + a[1]).c_str());
            if (!w) { err = "no window '" + a[1] + "'"; return false; }
            const bool front = w->DockIsActive ? w->DockTabIsVisible : w->Active;
            Automation::Report("TAB " + a[1] + (front ? " front" : " behind"));
            if (front != (a[2] == "1")) { err = a[1] + (front ? " is the front tab" : " is not the front tab"); return false; }
            return true;
        });
        // expect_panel_open <name> <0|1>: whether the panel is open (the FindPanelVisibilityFlag names: lighting, inspector
        // ...)
        Automation::RegisterCommand("expect_panel_open", [this](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "expect_panel_open <name> <0|1>"; return false; }
            bool* flag = FindPanelVisibilityFlag(a[1]);
            if (!flag) { err = "unknown panel '" + a[1] + "'"; return false; }
            Automation::Report("PANEL " + a[1] + (*flag ? " open" : " closed"));
            if (*flag != (a[2] == "1")) { err = a[1] + (*flag ? " is open" : " is closed"); return false; }
            return true;
        });
        // viewport_dump <folder> <frames>: the image shown in the Viewport over the next frames as PNG (frame_000000.png ...),
        // even if the size changes (the first frames of startup, 359). Since the frame is read back it makes the GPU wait every
        // frame
        Automation::RegisterCommand("viewport_dump", [this](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "viewport_dump <dir> <frames>"; return false; }
            std::error_code ec;
            std::filesystem::create_directories(a[1], ec);
            m_ViewportDumpDir = a[1];
            m_ViewportDumpIndex = 0;
            m_ViewportDumpCursor = 0;
            m_ViewportDumpLeft = std::max(0, std::atoi(a[2].c_str()));
            return true;
        });
        Automation::RegisterCommand("new_scene", [this](const Args&, std::string&) { NewScene(); return true; });
        // record_start [mp4|webm|gif|png] [fps=<n>] [quality=<0..1>] [fixed] [out=<dir>]: record the Game view
        // (fixed: an offline fixed step, every frame one video frame)
        Automation::RegisterCommand("record_start", [this](const Args& a, std::string& err) {
            if (!m_GamePanel) { err = "no game panel"; return false; }
            auto& rs = Recorder::Settings();
            bool fromViewport = false;   // 364: viewport = the image the Viewport shows (the default is Game)
            rs.FixedTimeStep = false;
            for (size_t i = 1; i < a.size(); ++i)
            {
                const std::string& f = a[i];
                if (f == "mp4" || f == "webm" || f == "gif" || f == "png")
                    rs.Format = f == "webm" ? RecordingFormat::WebM : f == "gif" ? RecordingFormat::GIF : f == "png" ? RecordingFormat::PNGSequence : RecordingFormat::MP4;
                else if (f == "fixed")
                    rs.FixedTimeStep = true;
                else if (f.rfind("fps=", 0) == 0)
                    rs.FrameRate = std::clamp(std::atoi(f.c_str() + 4), 1, 240);
                else if (f.rfind("quality=", 0) == 0)
                    rs.Quality = std::clamp((float)std::atof(f.c_str() + 8), 0.0f, 1.0f);
                else if (f.rfind("out=", 0) == 0)
                    rs.OutputDirectory = f.substr(4);
                else if (f.rfind("size=", 0) == 0)
                {
                    // size=1280x720: the full output resolution (249), size=0 turns it off
                    const size_t x = f.find('x', 5);
                    rs.OutputWidth = x == std::string::npos ? 0 : std::atoi(f.c_str() + 5);
                    rs.OutputHeight = x == std::string::npos ? 0 : std::atoi(f.c_str() + x + 1);
                }
                else if (f == "viewport" || f == "game")
                    fromViewport = f == "viewport";
                else if (f == "audio" || f == "noaudio")
                    rs.RecordAudio = f == "audio";
                else { err = "unknown record_start option " + f; return false; }
            }
            return StartRecording(fromViewport, &err);
        });
        // expect_recording <width> <height> [audio]: the image size and the audio track of the last recording
        // (with ffprobe, 249)
        Automation::RegisterCommand("expect_recording", [](const Args& a, std::string& err) {
            Recorder::WaitForPendingSave();   // The file of a recording stopped with the Record button is finished in the background
            const std::string file = Recorder::GetLastOutput();
            if (file.empty() || !std::filesystem::exists(file)) { err = "no recording"; return false; }
            std::filesystem::path probe = std::filesystem::path(Recorder::FFmpegPath()).parent_path() /
#ifdef _WIN32
                "ffprobe.exe";
#else
                "ffprobe";
#endif
            if (!std::filesystem::exists(probe)) probe = "ffprobe";
            ProcessRunner run;
            std::string out;
            if (!run.Start("\"" + probe.string() + "\" -v error -show_entries stream=codec_type,width,height -of csv=p=0 \"" + file + "\"",
                           std::filesystem::path(file).parent_path()))
            { err = "ffprobe could not start"; return false; }
            for (int i = 0; i < 500 && run.IsRunning(); ++i) { out += run.ReadAvailable(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
            out += run.ReadAvailable();
            Automation::Report("RECORDING streams: " + out);
            const std::string want = "video," + (a.size() > 2 ? a[1] + "," + a[2] : std::string());
            if (a.size() > 2 && out.find(want) == std::string::npos) { err = "no " + want + " stream: " + out; return false; }
            if (a.size() > 3 && a[3] == "audio" && out.find("audio") == std::string::npos) { err = "no audio stream: " + out; return false; }
            return true;
        });
        Automation::RegisterCommand("record_stop", [](const Args&, std::string&) {
            const float audio = Recorder::GetAudioSeconds();
            Recorder::Stop();
            Recorder::WaitForPendingSave();   // the test reads the file at once
            Automation::Report("RECORDED " + Recorder::GetLastOutput() + " (audio " + std::to_string(audio).substr(0, 5) + " s)"
                               + (Recorder::GetLastError().empty() ? std::string() : " error: " + Recorder::GetLastError()));
            return true;
        });
        // expect_recorded_frames <minimum>: the number of video frames of the last recording (364: with the Viewport in
        // front the recording took 0 frames)
        Automation::RegisterCommand("expect_recorded_frames", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "expect_recorded_frames <min>"; return false; }
            const uint32_t frames = Recorder::GetFrameCount();
            Automation::Report("RECORDED frames " + std::to_string(frames));
            if (frames < (uint32_t)std::max(0, std::atoi(a[1].c_str()))) { err = "only " + std::to_string(frames) + " frames recorded"; return false; }
            return true;
        });
        Automation::RegisterCommand("animator_open", [this](const Args& a, std::string& err) {
            if (!m_AnimatorPanel || a.size() < 2) { err = "animator_open <controller path>"; return false; }
            std::filesystem::path p(a[1]);
            if (p.is_relative() && Project::GetActive())
                p = Project::GetActiveProjectDirectory() / p;
            m_AnimatorPanel->OpenController(p.string());
            m_AnimatorPanel->SetOpen(true);
            Automation::WaitFrames(3);
            return m_AnimatorPanel->GetController() != nullptr;
        });
        Automation::RegisterCommand("animator_select", [this](const Args& a, std::string& err) {
            if (!m_AnimatorPanel || a.size() < 2) { err = "animator_select <node>"; return false; }
            m_AnimatorPanel->SelectNode(a[1]);
            return true;
        });
        // anim_param <entity> <param> <value>  (the runtime value in the active scene)
        Automation::RegisterCommand("anim_param", [this](const Args& a, std::string& err) {
            if (a.size() < 4 || !m_ActiveScene) { err = "anim_param <entity> <param> <value>"; return false; }
            Entity e = m_ActiveScene->FindEntityByTag(a[1]);
            if (!e) m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& t) { if (!e && t.Tag == a[1]) e = Entity{ id, m_ActiveScene.get() }; });
            if (!e || !e.HasComponent<AnimationComponent>()) { err = "no AnimationComponent on '" + a[1] + "'"; return false; }
            auto& ac = e.GetComponent<AnimationComponent>();
            for (auto& p : ac.Parameters)
            {
                if (p.Name != a[2]) continue;
                float v = std::stof(a[3]);
                p.FloatValue = v; p.IntValue = (int)v; p.BoolValue = v > 0.5f;
                return true;
            }
            err = "parameter '" + a[2] + "' not found";
            return false;
        });
        Automation::RegisterCommand("anim_expect", [this](const Args& a, std::string& err) {
            // anim_expect <entity> <param> <value | >v | <v>: the value of an Animation parameter (bool
            // 0/1)
            if (a.size() < 4 || !m_ActiveScene) { err = "anim_expect <entity> <param> <value>"; return false; }
            Entity e{};
            m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& t) { if (!e && t.Tag == a[1]) e = Entity{ id, m_ActiveScene.get() }; });
            if (!e || !e.HasComponent<AnimationComponent>()) { err = "no AnimationComponent on '" + a[1] + "'"; return false; }
            for (auto& p : e.GetComponent<AnimationComponent>().Parameters)
            {
                if (p.Name != a[2]) continue;
                const float have = p.Type == AnimParameterType::Float ? p.FloatValue : p.Type == AnimParameterType::Int ? (float)p.IntValue : (p.BoolValue ? 1.0f : 0.0f);
                Automation::Report("ANIM " + a[1] + "." + a[2] + " = " + std::to_string(have));
                const std::string& w = a[3];
                bool ok = w[0] == '>' ? have > std::stof(w.substr(1)) : w[0] == '<' ? have < std::stof(w.substr(1)) : std::fabs(have - std::stof(w)) < 1e-3f;
                if (!ok) { err = "value is " + std::to_string(have); return false; }
                return true;
            }
            err = "parameter '" + a[2] + "' not found";
            return false;
        });
        // camera <distance> <pitchDeg> <yawDeg> [fx fy fz]
        Automation::RegisterCommand("camera", [this](const Args& a, std::string& err) {
            if (!m_ViewportPanel || a.size() < 4) { err = "camera <distance> <pitchDeg> <yawDeg> [fx fy fz]"; return false; }
            auto& cam = m_ViewportPanel->GetEditorCamera();
            if (a.size() >= 7)
                cam.SetFocalPoint({ std::stof(a[4]), std::stof(a[5]), std::stof(a[6]) });
            cam.SetPitch(glm::radians(std::stof(a[2])));
            cam.SetYaw(glm::radians(std::stof(a[3])));
            cam.SetDistance(std::stof(a[1]));
            Automation::WaitFrames(2);
            return true;
        });
        // camera_fly <right> <up> <forward> <frames>: the editor camera moves continuously every frame at the given speed (m / s), then
        // stops at once (the same as a fast forward flight with a right click + Shift+W; since the camera command waits 2 frames per
        // step it is stop-and-go)
        Automation::RegisterCommand("camera_fly", [this](const Args& a, std::string& err) {
            if (!m_ViewportPanel || a.size() < 5) { err = "camera_fly <right> <up> <forward> <frames>"; return false; }
            s_AutomationFly.LocalVelocity = { std::stof(a[1]), std::stof(a[2]), std::stof(a[3]) };
            s_AutomationFly.Frames = std::max(0, std::stoi(a[4]));
            // It does not wait: so the following commands (a screenshot every frame) can run while
            // the motion goes on
            return true;
        });
        // camera_spin <yaw degrees/s> <pitch degrees/s> <frames>: the editor camera turns at a constant speed every frame, then
        // stops at once (a fixed 1/60 s step: to measure TAA's behaviour while turning)
        Automation::RegisterCommand("camera_spin", [this](const Args& a, std::string& err) {
            if (!m_ViewportPanel || a.size() < 4) { err = "camera_spin <yawDegPerSec> <pitchDegPerSec> <frames> [inplace]"; return false; }
            s_AutomationSpin.RateDeg = { std::stof(a[1]), std::stof(a[2]) };
            s_AutomationSpin.Frames = std::max(0, std::stoi(a[3]));
            s_AutomationSpin.InPlace = a.size() >= 5 && a[4] == "inplace";
            return true;
        });
        // jitter_phase <0-15>: the Viewport's jitter sequences continue from this phase and its temporal histories restart. The phase only
        // advances in the frames the Viewport draws: a measure taken while moving (the gaps between the pyramid's cubes during a dolly)
        // depended on how long the Viewport had been hidden before (the tab left in front by the previous session); a test can now measure
        // every phase
        Automation::RegisterCommand("jitter_phase", [this](const Args& a, std::string& err) {
            // jitter_phase <n> [game]: the Viewport's stack, or the Game view's with "game"
            const bool game = a.size() >= 3 && a[2] == "game";
            if (a.size() < 2 || (game ? !m_GamePanel : !m_ViewportPanel)) { err = "jitter_phase <0-17> [game]"; return false; }
            PostProcessStack& st = game ? m_GamePanel->GetPostProcessStack() : m_ViewportPanel->GetPostProcessStack();
            st.AlignJitterPhase((uint32_t)std::max(0, std::atoi(a[1].c_str())));
            return true;
        });
        Automation::RegisterCommand("camera_info", [this](const Args&, std::string& err) {
            if (!m_ViewportPanel) { err = "no viewport"; return false; }
            auto& c = m_ViewportPanel->GetEditorCamera();
            char buf[256];
            const glm::vec2 vp = m_ViewportPanel->GetViewportSize();
            snprintf(buf, sizeof(buf), "CAMERA mode=%d pos=(%.4f,%.4f,%.4f) focal=(%.4f,%.4f,%.4f) dist=%.4f pitch=%.5f yaw=%.5f ortho=%.2f clip=%.3f..%.1f viewport=%.3fx%.3f at (%.3f,%.3f)",
                     (int)c.GetCameraMode(), c.GetPosition().x, c.GetPosition().y, c.GetPosition().z, c.GetFocalPoint().x, c.GetFocalPoint().y,
                     c.GetFocalPoint().z, c.GetDistance(), c.GetPitch(), c.GetYaw(), c.GetOrthographicSize(), c.GetNearClip(), c.GetFarClip(), vp.x, vp.y,
                     EditorState::Get().GetViewportBounds()[0].x, EditorState::Get().GetViewportBounds()[0].y);
            Automation::Report(buf);
            return true;
        });
        Automation::RegisterCommand("camera_mode", [this](const Args& a, std::string& err) {
            if (!m_ViewportPanel || a.size() < 2) { err = "camera_mode 2d|3d"; return false; }
            m_ViewportPanel->GetEditorCamera().SetCameraMode(a[1] == "2d" ? EditorCameraMode::Orthographic2D : EditorCameraMode::Perspective3D);
            Automation::WaitFrames(2);
            return true;
        });
        // gizmo_drag <x|y|z> <pixels>: finds the selected object's move arrow on screen and drags it
        // along the axis (UI elements with local axes). For testing the gizmo behaviour with a real
        // mouse.
        Automation::RegisterCommand("gizmo_drag", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ViewportPanel) { err = "gizmo_drag <x|y|z> <pixels>"; return false; }
            Entity e = EditorState::Get().GetSelectedEntity();
            if (!e || !e.HasComponent<TransformComponent>()) { err = "nothing selected"; return false; }
            const glm::vec2* b = EditorState::Get().GetViewportBounds();
            const glm::vec2 size = b[1] - b[0];
            auto& cam = m_ViewportPanel->GetEditorCamera();
            const glm::mat4 vp = cam.GetViewProjection();
            const glm::mat4& world = e.GetComponent<TransformComponent>().WorldTransform;
            const glm::vec3 p = glm::vec3(world[3]);
            if (a[1] == "center")
            {
                // gizmo_drag center <dx> <dy>: presses the move gizmo's centre and drags it by (dx, dy) pixels (Liste 6 item 5)
                if (a.size() < 4) { err = "gizmo_drag center <dx> <dy>"; return false; }
                const glm::vec4 c = vp * glm::vec4(p, 1.0f);
                const glm::vec2 n = glm::vec2(c) / c.w;
                const glm::vec2 s0(b[0].x + (n.x * 0.5f + 0.5f) * size.x, b[0].y + (0.5f - n.y * 0.5f) * size.y);
                Automation::QueueMouseDrag(s0.x, s0.y, s0.x + std::stof(a[2]), s0.y + std::stof(a[3]), 24, 0);
                return true;
            }
            const int axis = a[1] == "y" ? 1 : (a[1] == "z" ? 2 : 0);
            glm::vec3 dir(0.0f);
            dir[axis] = 1.0f;
            if (e.HasComponent<RectTransformComponent>())
                dir = glm::normalize(glm::vec3(world[axis]));
            auto toScreen = [&](const glm::vec3& w) {
                glm::vec4 c = vp * glm::vec4(w, 1.0f);
                glm::vec2 n = glm::vec2(c) / c.w;
                return glm::vec2(b[0].x + (n.x * 0.5f + 0.5f) * size.x, b[0].y + (0.5f - n.y * 0.5f) * size.y);
            };
            const glm::vec2 s0 = toScreen(p);
            glm::vec2 sd = toScreen(p + dir * std::max(cam.GetDistance(), 1.0f) * 0.05f) - s0;
            if (glm::length(sd) < 1e-4f) { err = "axis points at the camera"; return false; }
            sd = glm::normalize(sd);
            const float pixels = std::stof(a[2]);
            const glm::vec2 grab = s0 + sd * 30.0f;   // the viewport bounds are already absolute screen coordinates
            Automation::QueueMouseDrag(grab.x, grab.y, grab.x + sd.x * pixels, grab.y + sd.y * pixels, 24, 0);
            return true;
        });
        // drag_entity <name> <target name>: presses the named object (the middle of its bounds on screen) and drags it onto the top of
        // the target object; collisions <on|off>: the Collide toggle of the ribbon (Liste 6 item 5)
        Automation::RegisterCommand("drag_entity", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ViewportPanel || !m_ActiveScene) { err = "drag_entity <name> <target name>"; return false; }
            auto find = [&](const std::string& name) {
                Entity found{};
                m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto id, auto& tag) { if (!found && tag.Tag == name) found = Entity{ id, m_ActiveScene.get() }; });
                return found;
            };
            Entity e = find(a[1]), t = find(a[2]);
            if (!e || !t) { err = "entity not found"; return false; }
            const glm::vec2* b = EditorState::Get().GetViewportBounds();
            const glm::vec2 size = b[1] - b[0];
            const glm::mat4 vp = m_ViewportPanel->GetEditorCamera().GetViewProjection();
            auto toScreen = [&](const glm::vec3& w) {
                const glm::vec4 c = vp * glm::vec4(w, 1.0f);
                const glm::vec2 n = glm::vec2(c) / c.w;
                return glm::vec2(b[0].x + (n.x * 0.5f + 0.5f) * size.x, b[0].y + (0.5f - n.y * 0.5f) * size.y);
            };
            auto top = [&](Entity x) {
                glm::vec3 lo(0.0f), hi(0.0f);
                ScenePicking::GetLocalBounds(x, lo, hi);
                const glm::mat4& w = x.GetComponent<TransformComponent>().WorldTransform;
                return glm::vec3(w * glm::vec4(0.5f * (lo.x + hi.x), hi.y, 0.5f * (lo.z + hi.z), 1.0f));
            };
            const glm::vec2 from = toScreen(top(e) - glm::vec3(0.0f, 0.05f, 0.0f)), to = toScreen(top(t));
            Automation::QueueMouseDrag(from.x, from.y, to.x, to.y, 24, 0);
            return true;
        });
        Automation::RegisterCommand("collisions", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "collisions <on|off>"; return false; }
            EditorState::Get().SetCollisionsEnabled(a[1] == "on");
            return true;
        });
        // skybox <equirect hdr/png path | none>: loads a sky as in the Lighting panel
        Automation::RegisterCommand("skybox", [this](const Args& a, std::string& err) {
            if (a.size() < 2 || !m_ActiveScene) { err = "skybox <path|none>"; return false; }
            if (a[1] == "none")
            {
                m_ActiveScene->SetSkybox(nullptr);
                return true;
            }
            std::string path = a[1];
            if (std::filesystem::path(path).is_relative() && Project::GetActive())
            {
                auto candidate = Project::GetActiveProjectDirectory() / path;
                if (std::filesystem::exists(candidate)) path = candidate.string();
            }
            auto cube = Cubemap::CreateFromEquirectangular(path, 1024);
            if (!cube || !cube->GetRendererID()) { err = "cannot load skybox " + path; return false; }
            m_ActiveScene->SetSkybox(cube);
            m_ActiveScene->InvalidateReflectionProbes();
            Automation::WaitFrames(3);
            return true;
        });
        // ortho_size <size> | ortho_size ppu <pixels per unit>: the 2D view height; ppu: 1 unit is exactly that many screen pixels (a 1:1 sprite
        // check)
        Automation::RegisterCommand("ortho_size", [this](const Args& a, std::string& err) {
            if (!m_ViewportPanel || a.size() < 2) { err = "ortho_size <size> | ortho_size ppu <n>"; return false; }
            if (a[1] == "ppu" && a.size() > 2)
            {
                const glm::vec2 vp = m_ViewportPanel->GetViewportSize();
                const float ppu = std::max(std::stof(a[2]), 1e-3f);
                m_ViewportPanel->GetEditorCamera().SetOrthographicSize(vp.y / (2.0f * ppu));
                Automation::Report("VIEWPORT " + std::to_string((int)vp.x) + "x" + std::to_string((int)vp.y));
                return true;
            }
            m_ViewportPanel->GetEditorCamera().SetOrthographicSize(std::stof(a[1]));
            return true;
        });
        Automation::RegisterCommand("save_scene", [this](const Args&, std::string&) { SaveScene(); return true; });
        // save_project: File > Save Project (the open scene and the .cqproj)
        Automation::RegisterCommand("save_project", [this](const Args&, std::string&) { SaveProject(); return true; });
        // expect_unsaved <true|false>: unsaved change detection (the close question uses it)
        Automation::RegisterCommand("expect_unsaved", [this](const Args& a, std::string& err) {
            const bool want = a.size() > 1 && (a[1] == "true" || a[1] == "1");
            const bool got = HasUnsavedChanges();
            Automation::Report(std::string("UNSAVED ") + (got ? "true" : "false"));
            if (got != want) { err = std::string("unsaved changes: ") + (got ? "true" : "false"); return false; }
            return true;
        });
        // save_scene_as <path>: Save As without a dialog
        Automation::RegisterCommand("save_scene_as", [this](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "save_scene_as <path>"; return false; }
            // A relative path is relative to the project (it used to write relative to the editor's working
            // folder, under build/bin/Assets)
            std::filesystem::path target(a[1]);
            if (target.is_relative() && !Project::GetActiveProjectDirectory().empty())
                target = Project::GetActiveProjectDirectory() / target;
            std::error_code ec;
            std::filesystem::create_directories(target.parent_path(), ec);
            m_CurrentScenePath = target.string();
            SaveScene();
            return std::filesystem::exists(m_CurrentScenePath);
        });
        // 394: file_expect_same <a> <b> [different]: two files are byte-identical (or different) | expect_entity_order <name1> <name2> ...: the
        // named objects are in this order in the scene's persistent order (others may be in between)
        Automation::RegisterCommand("file_expect_same", [](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "file_expect_same <a> <b> [different]"; return false; }
            auto resolve = [](const std::string& p) {
                std::filesystem::path t(p);
                if (t.is_relative() && !Project::GetActiveProjectDirectory().empty())
                    t = Project::GetActiveProjectDirectory() / t;
                return t;
            };
            std::ifstream fa(resolve(a[1]), std::ios::binary), fb(resolve(a[2]), std::ios::binary);
            if (!fa || !fb) { err = "cannot read " + (fa ? a[2] : a[1]); return false; }
            const std::string da((std::istreambuf_iterator<char>(fa)), {}), db((std::istreambuf_iterator<char>(fb)), {});
            const bool same = da == db;
            Automation::Report(std::string("FILES ") + (same ? "same" : "differ") + " (" + std::to_string(da.size()) + " / " + std::to_string(db.size()) + " bytes)");
            const bool wantDifferent = a.size() > 3 && a[3] == "different";
            if (same == wantDifferent) { err = same ? "files are identical" : "files differ"; return false; }
            return true;
        });
        // expect_game_maximized <true|false>: is the Game view maximised (Maximize On Play + playing); the mouse lock and the flag are
        // reported too
        Automation::RegisterCommand("expect_game_maximized", [this](const Args& a, std::string& err) {
            const bool want = a.size() > 1 && (a[1] == "true" || a[1] == "1");
            const bool got = m_GamePanel && m_GamePanel->IsMaximized();
            Automation::Report(std::string("GAME maximized ") + (got ? "true" : "false") + " flag " + (GameViewSettings::Get().MaximizeOnPlay ? "on" : "off") +
                               " cursor " + std::to_string(Input::GetAppliedCursorMode()) + (Input::IsCursorReleased() ? " released" : ""));
            if (got != want) { err = std::string("Game view maximized: ") + (got ? "true" : "false"); return false; }
            return true;
        });
        // log_expect <text> [absent]: is there a message containing the text in the log history (the
        // Log panel) (or not)
        Automation::RegisterCommand("log_expect", [](const Args& a, std::string& err) {
            if (a.size() < 2) { err = "log_expect <text> [absent]"; return false; }
            bool found = false;
            for (const auto& m : Log::GetLogHistory())
                if (m.Text.find(a[1]) != std::string::npos) { found = true; break; }
            const bool wantAbsent = a.size() > 2 && a[2] == "absent";
            if (found == wantAbsent) { err = found ? "logged: " + a[1] : "not logged: " + a[1]; return false; }
            return true;
        });
        // file_expect_contains <file> <text> [absent]: is the text in the file (or not)
        Automation::RegisterCommand("file_expect_contains", [](const Args& a, std::string& err) {
            if (a.size() < 3) { err = "file_expect_contains <file> <text> [absent]"; return false; }
            std::filesystem::path t(a[1]);
            if (t.is_relative() && !Project::GetActiveProjectDirectory().empty())
                t = Project::GetActiveProjectDirectory() / t;
            const bool wantAbsent = a.size() > 3 && a[3] == "absent";
            std::ifstream f(t, std::ios::binary);
            if (!f)
            {
                if (wantAbsent)
                    return true;   // no file: no text either
                err = "cannot read " + a[1];
                return false;
            }
            const std::string text((std::istreambuf_iterator<char>(f)), {});
            const bool found = text.find(a[2]) != std::string::npos;
            if (found == wantAbsent) { err = found ? "text found: " + a[2] : "text not found: " + a[2]; return false; }
            return true;
        });
        Automation::RegisterCommand("expect_entity_order", [this](const Args& a, std::string& err) {
            if (a.size() < 3 || !m_ActiveScene) { err = "expect_entity_order <name> <name> ..."; return false; }
            std::vector<std::string> names;
            for (entt::entity e : m_ActiveScene->GetEntityOrder())
                names.push_back(m_ActiveScene->m_Registry.get<TagComponent>(e).Tag);
            size_t pos = 0;
            for (size_t k = 1; k < a.size(); ++k)
            {
                auto it = std::find(names.begin() + (std::ptrdiff_t)pos, names.end(), a[k]);
                if (it == names.end()) { err = a[k] + " is missing or out of order"; return false; }
                pos = (size_t)(it - names.begin()) + 1;
            }
            return true;
        });
        // write_recovery: run the auto save at once (without waiting for the timer)
        Automation::RegisterCommand("write_recovery", [this](const Args&, std::string&) { WriteRecoverySnapshot(); return true; });
    }

    void EditorLayer::NewProject()
    {
        m_ShowNewProjectPopup = true;
    }

    void EditorLayer::OpenProject()
    {
        nfdu8char_t* outPath = nullptr;
        nfdfilteritem_t filters[1] = { { "Project Files", "cqproj,cqproject" } };
        nfdresult_t result = NFD_OpenDialogU8(&outPath, filters, 1, nullptr);
        
        if (result == NFD_OKAY)
        {
            auto project = std::make_shared<Project>();
            ProjectSerializer serializer(project);
            if (serializer.Deserialize(outPath))
                RequestProjectSwitch(project->GetProjectDirectory());
            else
                CQ_CORE_ERROR("Failed to open project: {0}", outPath);
            NFD_FreePathU8(outPath);
        }
    }

    void EditorLayer::RequestProjectSwitch(const std::filesystem::path& projectDir)
    {
        // The project used to change in the same process: an open Prefab Mode did not close, and pressing Play (while Prefab Mode
        // closed) restored the scene the previous project had stored (after switching from EmberTrail to Tetris, EmberTrail's Menu
        // scene played in Tetris); the Content Browser's search, the open code tabs and the caches carried over too (302). Unity,
        // Unreal and Godot restart the editor when opening a project: first a normal shutdown (Prefab Mode is saved, the unsaved
        // scene is asked about), then main reopens with the new project. If the question is cancelled the switch is cancelled too
        if (!EditorState::Get().IsEditing())
            OnStopButtonPressed();
        const std::string exe = FileSystem::GetExecutablePath();
        if (exe.empty())
        {
            CQ_CORE_ERROR("Open Project: cannot find the editor executable to restart with {0}", projectDir.string());
            return;
        }
        CQ_CORE_INFO("Opening project {0}: the editor restarts", projectDir.string());
        Application::SetRelaunch({ exe, projectDir.string() });
        Application::Get().Close(false);
    }

    void EditorLayer::SaveProject()
    {
        // Save the open scene first
        SaveScene();

        auto project = Project::GetActive();
        if (!project)
            return;

        // If the project already has a folder, write over it directly
        std::filesystem::path projectPath = project->GetProjectDirectory();
        if (!projectPath.empty())
        {
            // Over the existing .cqproj file (the product name may differ from the file name)
            std::filesystem::path projectFilePath = Project::GetActiveProjectFile();
            ProjectSerializer serializer(project);
            serializer.Serialize(projectFilePath);
            CQ_CORE_INFO("Project saved: {0}", projectFilePath.string());
        }
        else
        {
            nfdu8char_t* outPath = nullptr;
            nfdfilteritem_t filters[1] = { { "Project Files", "cqproj" } };
            nfdresult_t result = NFD_SaveDialogU8(&outPath, filters, 1, nullptr, "MyProject.cqproj");
            
            if (result == NFD_OKAY)
            {
                ProjectSerializer serializer(project);
                serializer.Serialize(outPath);
                CQ_CORE_INFO("Project saved as: {0}", outPath);
                NFD_FreePathU8(outPath);
            }
        }
    }

    void EditorLayer::HandleKeyboardShortcuts()
    {
        auto& io = ImGui::GetIO();
        bool ctrl = io.KeyCtrl;
        bool shift = io.KeyShift;

        bool textActive = io.WantTextInput;
        // If the Content Browser is focused, asset shortcuts like copy / delete / F2 apply to the files (the panel handles
        // them itself). While windows with their own selection (Animation: keys, Timeline: clips, Animator: states, Sprite
        // Editor, Input Actions) are focused, Delete / Ctrl+C / Ctrl+D... belong to that window; the object in the scene
        // is not deleted (as in Unity)
        bool panelOwnsKeys = false;
        for (ImGuiWindow* w = GImGui->NavWindow; w && !panelOwnsKeys; w = w->ParentWindow)
            for (const char* id : { "###AnimationWindow", "###Timeline", "###Animator", "###Sprite Editor", "###InputActionsEditor" })
                if (std::strstr(w->Name, id))
                    panelOwnsKeys = true;
        const bool assetFocus = (m_ContentBrowserPanel && m_ContentBrowserPanel->IsFocused()) || panelOwnsKeys;
        // Ctrl+1 - 9 are bookmarks in the Visual Script window
        bool toolKeysTaken = panelOwnsKeys;
        for (ImGuiWindow* w = GImGui->NavWindow; w && !toolKeysTaken; w = w->ParentWindow)
            toolKeysTaken = std::strstr(w->Name, "###VisualScript") != nullptr;

        // Unity play shortcuts: Ctrl+P Play / Stop, Ctrl+Shift+P Pause / Resume, Ctrl+Alt+P Step (also while the game view is
        // focused)
        if (ctrl && !textActive && ImGui::IsKeyPressed(ImGuiKey_P, false))
        {
            auto& state = EditorState::Get();
            const bool editing = state.IsEditing(), paused = state.IsPaused(), playing = state.IsPlaying();
            if (io.KeyAlt)
            {
                if (!editing)
                {
                    if (playing) OnPauseButtonPressed();
                    m_StepFrame = true;
                }
            }
            else if (shift)
            {
                if (!editing)
                {
                    if (paused) OnPlayButtonPressed();
                    else OnPauseButtonPressed();
                }
            }
            else if (editing) OnPlayButtonPressed();
            else OnStopButtonPressed();
            return;
        }
        // While playing with the game view focused the keys belong to the game: Ctrl+A / Ctrl+D (crouch-walking) do not select or
        // duplicate the objects in the scene
        if (!EditorState::Get().IsEditing() && m_GamePanel && (m_GamePanel->IsViewportFocused() || m_GameMouseCaptured))
            return;

        if (ctrl && !textActive && ImGui::IsKeyPressed(ImGuiKey_Z))
        {
            if (UndoRedoManager::Get().CanUndo())
                PerformUndo();
        }
        else if (ctrl && !textActive && ImGui::IsKeyPressed(ImGuiKey_Y))
        {
            if (UndoRedoManager::Get().CanRedo())
                PerformRedo();
        }
        else if (ctrl && !textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_C))
        {
            EditCopy();
        }
        else if (ctrl && !textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_X))
        {
            EditCut();
        }
        else if (ctrl && !textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_V))
        {
            EditPaste();
        }
        else if (ctrl && !textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_D))
        {
            EditDuplicate();
        }
        else if (ctrl && !textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_A))
        {
            EditSelectAll();
        }
        else if (!textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_F2))
        {
            auto& state = EditorState::Get();
            if (state.HasSelection())
            {
                if (m_HierarchyPanel)
                    m_HierarchyPanel->StartRename(state.GetSelectedEntity());
            }
        }
        else if (!textActive && !assetFocus && ImGui::IsKeyPressed(ImGuiKey_Delete))
        {
            auto& state = EditorState::Get();
            if (state.HasSelection())
                EditDelete();
        }
        else if (ctrl && !shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_N))
        {
            RequestNewScene();
        }
        else if (ctrl && !shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_O))
        {
            OpenScene();
        }
        else if (ctrl && !shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_S))
        {
            SaveScene();
        }
        else if (ctrl && shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_S))
        {
            SaveSceneAs();
        }
        else if (ctrl && shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_B, false))
        {
            // Unity: Ctrl+Shift+B Build Settings
            m_ShowBuildSettings = true;
            m_PendingFocusWindow = "###BuildSettings";
        }
        else if (ctrl && !shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_6, false))
        {
            // Unity: Ctrl+6 Animation
            m_ShowAnimation = !m_ShowAnimation;
            if (m_ShowAnimation)
                m_PendingFocusWindow = "###AnimationWindow";
        }
        else if (ctrl && !shift && !textActive && ImGui::IsKeyPressed(ImGuiKey_7, false))
        {
            // Unity: Ctrl+7 Profiler
            m_ShowProfiler = !m_ShowProfiler;
            if (m_ShowProfiler)
                m_PendingFocusWindow = "###Profiler";
        }
        else if (ctrl && !shift && !io.KeyAlt && !textActive && !toolKeysTaken && m_ViewportPanel && EditorState::Get().IsEditing()
                 && (ImGui::IsKeyPressed(ImGuiKey_1, false) || ImGui::IsKeyPressed(ImGuiKey_2, false) || ImGui::IsKeyPressed(ImGuiKey_3, false) || ImGui::IsKeyPressed(ImGuiKey_4, false)))
        {
            // Roblox Studio: Ctrl+1 Select, Ctrl+2 Move, Ctrl+3 Scale, Ctrl+4 Rotate (a second way to the tools, also while the Viewport has the keyboard)
            m_ViewportPanel->SetGizmoType(ImGui::IsKeyPressed(ImGuiKey_1, false) ? -1 : ImGui::IsKeyPressed(ImGuiKey_2, false) ? (int)ImGuizmo::TRANSLATE
                                          : ImGui::IsKeyPressed(ImGuiKey_3, false) ? (int)ImGuizmo::SCALE : (int)ImGuizmo::ROTATE);
        }
        else if (!ctrl && !io.KeyAlt && !textActive && m_ViewportPanel && !ImGui::IsMouseDown(ImGuiMouseButton_Right) && EditorState::Get().IsEditing())
        {
            // Unity tool shortcuts. While the Viewport has the keyboard W A S D Q E move its camera: there Q W E R leave the tool alone (it changed with
            // every step through the scene), Ctrl+1 - 4 below work everywhere
            const bool cameraKeys = EditorState::Get().IsViewportFocused();
            if (!cameraKeys && ImGui::IsKeyPressed(ImGuiKey_Q, false)) m_ViewportPanel->SetGizmoType(-1);
            else if (!cameraKeys && ImGui::IsKeyPressed(ImGuiKey_W, false)) m_ViewportPanel->SetGizmoType(ImGuizmo::TRANSLATE);
            else if (!cameraKeys && ImGui::IsKeyPressed(ImGuiKey_E, false)) m_ViewportPanel->SetGizmoType(ImGuizmo::ROTATE);
            else if (!cameraKeys && ImGui::IsKeyPressed(ImGuiKey_R, false)) m_ViewportPanel->SetGizmoType(ImGuizmo::SCALE);
            else if (ImGui::IsKeyPressed(ImGuiKey_T, false)) m_ViewportPanel->SetGizmoType(ViewportPanel::kGizmoRect);
            else if (ImGui::IsKeyPressed(ImGuiKey_Y, false)) m_ViewportPanel->SetGizmoType(ImGuizmo::UNIVERSAL);
            // Unity: X switches the handle rotation between Global and Local (the ribbon button's tooltip names it)
            else if (ImGui::IsKeyPressed(ImGuiKey_X, false)) EditorState::Get().ToggleGizmoMode();
        }
    }

    void EditorLayer::SaveUndoState()
    {
    }

    void EditorLayer::PerformUndo()
    {
        UndoRedoManager::Get().Undo();
        UpdateHierarchySelection();
    }

    void EditorLayer::PerformRedo()
    {
        UndoRedoManager::Get().Redo();
        UpdateHierarchySelection();
    }

    void EditorLayer::RefreshAllPanels()
    {
        m_PanelSceneContext = m_ActiveScene.get();
        if (m_MultiplayerPanel) m_MultiplayerPanel->SetContext(m_ActiveScene);
        if (m_TimelinePanel) m_TimelinePanel->SetContext(m_ActiveScene);
        if (m_AnimationWindow) m_AnimationWindow->SetContext(m_ActiveScene);
        if (m_HierarchyPanel) m_HierarchyPanel->SetContext(m_ActiveScene);
        if (m_InspectorPanel) m_InspectorPanel->SetContext(m_ActiveScene.get());
        if (m_ViewportPanel) m_ViewportPanel->SetContext(m_ActiveScene);
        // 295: while Prefab Mode is open during play the Game view keeps running the game
        if (m_GamePanel) m_GamePanel->SetContext((m_PrefabStage.Active && m_RuntimeScene && !EditorState::Get().IsEditing()) ? m_RuntimeScene : m_ActiveScene);
        if (m_LightingPanel) m_LightingPanel->SetContext(m_ActiveScene);
        if (m_ProjectSettingsPanel) m_ProjectSettingsPanel->SetContext(m_ActiveScene);
        if (m_AnimatorPanel) m_AnimatorPanel->SetContext(m_ActiveScene.get());
        if (m_ShaderEditorPanel) m_ShaderEditorPanel->SetContext(m_ActiveScene.get());
        if (m_AIPanel) m_AIPanel->SetContext(m_ActiveScene);
        if (m_TerrainPanel) m_TerrainPanel->SetContext(m_ActiveScene.get());
        if (m_TilePalettePanel)
        {
            m_TilePalettePanel->SetContext(m_ActiveScene.get());
            m_TilePalettePanel->SetSceneRef(m_ActiveScene);
        }
        // A selection belonging to another scene (it may be deleted) is dropped; only the pointer
        // is compared
        bool stale = false;
        for (auto& e : EditorState::Get().GetSelectedEntities())
            stale |= e.GetScene() != m_ActiveScene.get();
        if (stale)
            SelectEntityEverywhere({});
    }

    void EditorLayer::UpdateHierarchySelection()
    {
        auto& state = EditorState::Get();
        if (m_HierarchyPanel)
        {
            if (state.HasSelection())
                m_HierarchyPanel->SetSelectedEntity(state.GetSelectedEntity());
            else
                m_HierarchyPanel->SetSelectedEntity({});
        }
    }

    void EditorLayer::EditCopy()
    {
        auto& state = EditorState::Get();
        if (!state.HasSelection())
            return;

        state.CopyEntities(state.GetSelectedEntities());
        CQ_CORE_INFO("Copied {0} entity/entities to clipboard", state.GetSelectionCount());
    }

    void EditorLayer::EditCut()
    {
        auto& state = EditorState::Get();
        if (!state.HasSelection())
            return;

        state.CutEntities(state.GetSelectedEntities());
        CQ_CORE_INFO("Cut {0} entity/entities", state.GetSelectionCount());
    }

    void EditorLayer::EditPaste()
    {
        auto& state = EditorState::Get();
        if (!state.HasClipboardData())
            return;

        std::vector<Entity> newEntities;
        auto& clipboard = state.GetClipboardEntities();
        bool wasCut = state.IsCutOperation();

        for (auto& srcEntity : clipboard)
        {
            if (!srcEntity)
                continue;

            auto cmd = std::make_shared<DuplicateEntityCommand>(m_ActiveScene, srcEntity);
            UndoRedoManager::Get().Execute(cmd);
            if (cmd->GetDuplicatedEntity())
                newEntities.push_back(cmd->GetDuplicatedEntity());
        }

        if (wasCut)
        {
            for (auto& srcEntity : clipboard)
            {
                if (srcEntity && srcEntity.GetScene() == m_ActiveScene.get())
                {
                    auto cmd = std::make_shared<DestroyEntityCommand>(m_ActiveScene, srcEntity);
                    UndoRedoManager::Get().Execute(cmd);
                }
            }
            state.FinalizeCut();
        }

        state.ClearClipboard();
        state.SelectMultipleEntities(newEntities);
        UpdateHierarchySelection();

        CQ_CORE_INFO("Pasted {0} entity/entities", newEntities.size());
    }

    void EditorLayer::EditDuplicate()
    {
        auto& state = EditorState::Get();
        if (!state.HasSelection())
            return;

        std::vector<Entity> newEntities;
        for (auto& entity : state.GetSelectedEntities())
        {
            if (!entity)
                continue;
            auto cmd = std::make_shared<DuplicateEntityCommand>(m_ActiveScene, entity);
            UndoRedoManager::Get().Execute(cmd);
            if (cmd->GetDuplicatedEntity())
                newEntities.push_back(cmd->GetDuplicatedEntity());
        }

        state.SelectMultipleEntities(newEntities);
        UpdateHierarchySelection();

        CQ_CORE_INFO("Duplicated {0} entity/entities", newEntities.size());
    }

    void EditorLayer::EditDelete()
    {
        auto& state = EditorState::Get();
        if (!state.HasSelection())
            return;

        // Only the topmost selected objects are deleted (the children go with them): with a parent and its child selected together,
        // deleting the parent left the child's handle invalid, and the editor crashed when its turn came (Unity deletes the root of
        // the selected subtree too)
        std::vector<Entity> roots;
        const auto& selected = state.GetSelectedEntities();
        for (const Entity& entity : selected)
        {
            if (!entity || entity.GetScene() != m_ActiveScene.get() || !entity.IsValid())
                continue;
            bool ancestorSelected = false;
            for (Entity p = entity.GetParent(); p && p.IsValid(); p = p.GetParent())
                if (std::find(selected.begin(), selected.end(), p) != selected.end())
                {
                    ancestorSelected = true;
                    break;
                }
            if (!ancestorSelected && std::find(roots.begin(), roots.end(), entity) == roots.end())
                roots.push_back(entity);
        }
        size_t count = roots.size();
        for (Entity entity : roots)
        {
            if (!entity.IsValid())
                continue;
            auto cmd = std::make_shared<DestroyEntityCommand>(m_ActiveScene, entity);
            UndoRedoManager::Get().Execute(cmd);
        }

        state.ClearSelection();
        UpdateHierarchySelection();
        if (m_InspectorPanel)
            m_InspectorPanel->SetSelectedEntity({});

        // Clear the Animator selection too
        {
            auto& selInfo = AnimatorPanel::GetSelectionInfo();
            selInfo.HasSelection = false;
            selInfo.IsState = false;
            selInfo.IsTransition = false;
            selInfo.StateName.clear();
            selInfo.TransitionFrom.clear();
            selInfo.TransitionTo.clear();
        }

        CQ_CORE_INFO("Deleted {0} entity/entities", count);
    }

    void EditorLayer::EditSelectAll()
    {
        auto& state = EditorState::Get();
        std::vector<Entity> allEntities;

        m_ActiveScene->m_Registry.view<TagComponent>().each([&](auto entityID, [[maybe_unused]] auto& tc)
        {
            Entity entity{ entityID, m_ActiveScene.get() };
            allEntities.push_back(entity);
        });

        state.SelectMultipleEntities(allEntities);

        if (m_HierarchyPanel && !allEntities.empty())
            m_HierarchyPanel->SetSelectedEntity(allEntities[0]);

        CQ_CORE_INFO("Selected all {0} entities", allEntities.size());
    }
}
