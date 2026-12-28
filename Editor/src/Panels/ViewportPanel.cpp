#include "ViewportPanel.h"
#include "StartupHold.h"
#include "Core/Recording/Recorder.h"
#include "UndoRedo/UndoRedoManager.h"
#include "HierarchyPanel.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Core/Input/Input.h"
#include "Core/Math/Math.h"
#include "StatsPanel.h"
#include "GameViewSettings.h"
#include "Renderer/RHI/RenderCommand.h"
#include "Renderer/PostProcess.h"
#include "Renderer/PathTracer.h"
#include "Renderer/EditorGrid.h"
#include "Core/Debug/DebugDraw.h"
#include <glad/glad.h>
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "AISystem/Navigation/NavAgents.h"
#include "Core/Audio/AudioEngine.h"
#include "Core/Time/TimeManager.h"
#include "Core/Tiering/QualitySettings.h"
#include "Scene/Scene.h"
#include "Scene/PostProcessVolume.h"
#include "Scene/ScenePicking.h"
#include "UI/UISystem.h"
#include "Scene/Components.h"
#include "EditorState.h"
#include "UI/EditorUI.h"
#include "AssetActions.h"
#include "Scripting/ScriptRuntime.h"
#include "Renderer/Renderer2D.h"
#include "Renderer/SpriteSheet.h"
#include "Renderer/RHI/Texture.h"
#include "Core/Serialization/SceneSerializer.h"
#include <stb_image.h>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

#include <imgui.h>
#include <ImGuizmo.h>
#include <IconsFontAwesome6.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include "Renderer/StbFlip.h"

namespace Conqueror::Editor
{
    namespace
    {
        constexpr float kToolbarHeight = 30.0f;

        // Toolbar button: in the accent colour if active
        bool ToolbarButton(const char* label, bool active, const char* tooltip, float width = 0.0f)
        {
            const ImVec4* colors = ImGui::GetStyle().Colors;
            if (active)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, UI::Colors::AccentDim);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::Colors::Accent);
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colors[ImGuiCol_ButtonHovered]);
            }
            bool pressed = ImGui::Button(label, ImVec2(width, kToolbarHeight - 6.0f));
            ImGui::PopStyleColor(2);
            if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("%s", tooltip);
            return pressed;
        }

        // A drop-down arrow (the settings of the button next to it)
        bool DropdownArrow(const char* id, const char* tooltip)
        {
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::PushID(id);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3.0f, ImGui::GetStyle().FramePadding.y));
            bool pressed = ImGui::Button(ICON_FA_CARET_DOWN, ImVec2(0.0f, kToolbarHeight - 6.0f));
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            ImGui::PopID();
            if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("%s", tooltip);
            return pressed;
        }

        void ToolbarSeparator()
        {
            ImGui::SameLine();
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + 5.0f), ImVec2(p.x, p.y + kToolbarHeight - 11.0f),
                                                ImGui::GetColorU32(ImGuiCol_Separator));
            ImGui::Dummy(ImVec2(1.0f, 1.0f));
            ImGui::SameLine();
        }

        const char* ShadingIcon(ViewportShading s)
        {
            switch (s)
            {
                case ViewportShading::Wireframe: return ICON_FA_DRAW_POLYGON;
                case ViewportShading::Unlit: return ICON_FA_LIGHTBULB;
                case ViewportShading::Normals: return ICON_FA_ARROWS_UP_TO_LINE;
                case ViewportShading::LightingOnly: return ICON_FA_SUN;
                case ViewportShading::MetallicRoughness: return ICON_FA_GEM;
                case ViewportShading::Metallic: return ICON_FA_GEM;
                case ViewportShading::Roughness: return ICON_FA_CIRCLE_HALF_STROKE;
                case ViewportShading::AmbientOcclusion: return ICON_FA_CIRCLE_HALF_STROKE;
                case ViewportShading::PathTracing: return ICON_FA_WAND_MAGIC_SPARKLES;
                default: return ICON_FA_CUBE;
            }
        }
    }

    const char* ViewportPanel::GetShadingName(ViewportShading shading)
    {
        switch (shading)
        {
            case ViewportShading::Shaded: return "Shaded";
            case ViewportShading::Wireframe: return "Wireframe";
            case ViewportShading::Unlit: return "Unlit";
            case ViewportShading::Normals: return "Normals";
            case ViewportShading::LightingOnly: return "Lighting Only";
            case ViewportShading::MetallicRoughness: return "Metallic / Roughness";
            case ViewportShading::Metallic: return "Metallic";
            case ViewportShading::Roughness: return "Roughness";
            case ViewportShading::AmbientOcclusion: return "Ambient Occlusion";
            case ViewportShading::PathTracing: return "Path Tracing";
            default: return "?";
        }
    }

    ViewportPanel::ViewportPanel()
    {
        FramebufferSpecification fbSpec;
        fbSpec.Width = 1280;
        fbSpec.Height = 720;
        fbSpec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::RED_INTEGER, FramebufferTextureFormat::Depth };
        m_Framebuffer = Framebuffer::Create(fbSpec);
    }

    void ViewportPanel::ApplyViewportSize(const glm::vec2& size)
    {
        m_ViewportSize = size;
        m_Framebuffer->Resize((uint32_t)size.x, (uint32_t)size.y);
        m_EditorCamera.SetViewportSize(size.x, size.y);
        if (m_Context)
            m_Context->OnViewportResize((uint32_t)size.x, (uint32_t)size.y);
    }

    void ViewportPanel::OnUpdate(Timestep ts)
    {
        // The camera is not updated if a gizmo is in use, the viewport is not focused or an ImGui text input is active (so the
        // camera does not run off while typing). While the game runs you can fly with WASD/QE too: the keyboard goes to the game
        // only while the Game view is focused.
        const bool wantText = ImGui::GetIO().WantTextInput;
        // Wheel: only while the mouse is over the view (even with the focus on another panel; scrolling in the Inspector
        // does not move the camera)
        m_EditorCamera.SetScrollEnabled(m_ViewportHovered);
        // Mouse navigation only if all the held buttons were pressed inside the view. A right click does not change the window focus:
        // when you right-clicked in the Hierarchy and came into the view holding it, the camera started rotating since the view stayed
        // focused
        bool mouseInView = true;
        for (int b = 0; b < 3; ++b)
            if (Input::IsMouseButtonPressed((MouseCode)b) && !m_MouseDownInView[b])
                mouseInView = false;
        m_EditorCamera.SetMouseNavigation(mouseInView);
        if (m_ViewportFocused && !ImGuizmo::IsUsing() && !ImGuizmo::IsUsingViewManipulate() && !wantText)
            m_EditorCamera.OnUpdate(ts, true);
        else if (m_ViewportHovered && !wantText)
            m_EditorCamera.UpdateScrollOnly();

        if (!m_Framebuffer || m_ViewportSize.x <= 0 || m_ViewportSize.y <= 0)
        {
            // The scene view is hidden (the Game tab in front): not drawn, but in edit mode the editor systems (constraints,
            // splines, Wind Zone, particle preview) still run every frame (as in Unity; the Game view shows the current scene)
            if (m_Context && !m_Context->IsRuntimeScene() && EditorState::Get().IsEditing())
                m_Context->UpdateEditorSystems(ts);
            return;
        }

        if (HoldIdleImage())
        {
            // Nothing changed: the last drawn image stays; the editor systems still run (as with a hidden Scene view). The temporal
            // history stays valid: the next draw continues it like a frame drawn every frame (no restart and no warm-up hitch)
            m_PostStack.ContinueHeldFrame();
            if (m_Context && !m_Context->IsRuntimeScene() && EditorState::Get().IsEditing())
                m_Context->UpdateEditorSystems(ts);
            return;
        }
        RenderViewWarm(ts, true);
        // 364: Viewport recording (started while Record Viewport was in front): the last image shown after the warm-up redraws
        if (m_RecordSource && Recorder::IsRecording())
            Recorder::SubmitFrame(m_Framebuffer->GetColorAttachmentRendererID(0), (uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y,
                                  ts.GetSeconds());
    }

    void ViewportPanel::RenderViewWarm(Timestep ts, bool updateScene)
    {
        RenderView(ts, updateScene);
        bool sizeOnly = false;
        uint32_t warmup = m_PostStack.TakeTemporalWarmup(nullptr, &sizeOnly);
        // 386: the warm-up spreads only if the size changed (every frame while the panel is dragged): one extra draw on every shown frame
        // (like GamePanel)
        if (warmup > 0 && sizeOnly)
        {
            m_PendingWarmup = warmup;
            warmup = 0;
        }
        else if (warmup > 0)
            m_PendingWarmup = 0;
        else if (m_PendingWarmup > 0)
            --m_PendingWarmup;   // the shown frame added a sample
        if (warmup == 0 && m_PendingWarmup > 0)
        {
            warmup = 1;
            --m_PendingWarmup;
        }
        // 291: while editing, what is behind a deleted / hidden object accumulates in the same frame
        // (PostProcessStack::TakeDisocclusionWarmup)
        if (m_Context && !m_Context->IsRuntimeScene() && EditorState::Get().IsEditing())
            warmup = std::max(warmup, m_PostStack.TakeDisocclusionWarmup(Renderer3D::HasVanishedObjects(&m_PostStack) ||
                                                                           Renderer3D::HasAppearedObjects(&m_PostStack)));
        for (uint32_t i = 0; i < warmup; ++i)
        {
            RenderView(Timestep(0.0f), false);
            // If the first redraw restarted the temporal method (the stale frame was drawn with another method and was dropped from the
            // history) the warm-up goes on with the new method's cycle
            if (i == 0)
                warmup = std::max(warmup, 1u + m_PostStack.TakeTemporalWarmup());
        }
    }

    // Draw the scene at the view's size. updateScene = false: drawing only (when the panel size changes in the ImGui frame it is redrawn
    // at the new size in the same frame; the editor systems do not advance a second time)
    static uint64_t SelectionKey()
    {
        uint64_t key = 1469598103934665603ull;
        for (const Entity& e : EditorState::Get().GetSelectedEntities())
            key = (key ^ (uint64_t)(uint32_t)(entt::entity)e) * 1099511628211ull;
        return key ^ EditorState::Get().GetSelectionCount();
    }

    bool ViewportPanel::HoldIdleImage()
    {
        // 1. Cases where the image must be drawn every frame: off, not editing, a live view (Realtime, particle previews, path tracing), a
        // recording / profiling run (a report of held frames would show nothing), a warm-up in progress
        const auto reset = [this]() { m_IdleStableFrames = 0; m_IdleHeldRun = 0; return false; };
        if (!m_IdleHoldEnabled || !m_Context || m_Context->IsRuntimeScene() || !EditorState::Get().IsEditing())
            return reset();
        if (m_ViewOptions.Realtime || m_Shading == ViewportShading::PathTracing || m_PendingWarmup > 0 || Recorder::IsRecording() ||
            Profiling::FrameProfiler::IsRecording())
            return reset();
        {
            auto particles = m_Context->m_Registry.view<ParticleSystemComponent>();
            for (auto e : particles)
                if (particles.get<ParticleSystemComponent>(e).EditorPreview)
                    return reset();
        }
        // 2. Input of any kind draws live (the hover highlight, a gizmo, a drag, a typed value, the wheel, a key)
        const ImGuiIO& io = ImGui::GetIO();
        bool input = ImGui::IsAnyItemActive() || ImGui::GetDragDropPayload() != nullptr || io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f ||
                     ImGuizmo::IsUsing() || ImGuizmo::IsOver();
        for (int b = 0; b < ImGuiMouseButton_COUNT && !input; ++b)
            input = io.MouseDown[b];
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END && !input; ++k)
            input = ImGui::IsKeyDown((ImGuiKey)k);
        const glm::vec2 mouse(io.MousePos.x, io.MousePos.y);
        if (m_ViewportHovered && mouse != m_IdleMousePos)
            input = true;
        m_IdleMousePos = mouse;
        // 3. Everything the image is a function of
        uint64_t sig = 1469598103934665603ull;
        const auto mix = [&sig](const void* data, size_t size) {
            const auto* bytes = static_cast<const unsigned char*>(data);
            for (size_t i = 0; i < size; ++i)
                sig = (sig ^ bytes[i]) * 1099511628211ull;
        };
        {
            const glm::mat4 vp = m_EditorCamera.GetViewProjection();
            mix(&vp, sizeof(vp));
            mix(&m_ViewportSize, sizeof(m_ViewportSize));
            const bool opts[] = { m_ViewOptions.Grid, m_ViewOptions.Gizmos, m_ViewOptions.Skybox, m_ViewOptions.Fog, m_ViewOptions.Shadows,
                                  m_ViewOptions.PostEffects, m_ViewOptions.Sprites2D, m_ViewOptions.UI, m_ViewOptions.ScreenUIInScene,
                                  m_ViewOptions.Colliders, m_ViewOptions.AllColliders };
            mix(opts, sizeof(opts));
            const int shading = (int)m_Shading;
            mix(&shading, sizeof(shading));
            const uint64_t selection = SelectionKey(), undo = UndoRedoManager::Get().GetVersion();
            mix(&selection, sizeof(selection));
            mix(&undo, sizeof(undo));
            const void* context = m_Context.get();
            mix(&context, sizeof(context));
            auto view = m_Context->m_Registry.view<TransformComponent>();
            uint32_t count = 0;
            for (auto entity : view)
            {
                const auto& t = view.get<TransformComponent>(entity);
                const float v[9] = { t.Position.x, t.Position.y, t.Position.z, t.Rotation.x, t.Rotation.y, t.Rotation.z, t.Scale.x, t.Scale.y, t.Scale.z };
                mix(v, sizeof(v));
                const uint32_t id = (uint32_t)entity;
                mix(&id, sizeof(id));
                ++count;
            }
            mix(&count, sizeof(count));
        }
        if (input || sig != m_IdleHoldSignature)
        {
            m_IdleHoldSignature = sig;
            return reset();
        }
        // 4. Unchanged: hold once the temporal history has settled (more than the jitter cycle of 16 frames, and the warm-up and settle paths
        // after a change); every 45th frame is drawn again so a change that nothing above sees (a texture that finished streaming) shows up
        constexpr uint32_t kSettleFrames = 72, kRefreshEvery = 45;
        if (m_IdleStableFrames < kSettleFrames)
        {
            ++m_IdleStableFrames;
            m_IdleHeldRun = 0;
            return false;
        }
        if (++m_IdleHeldRun >= kRefreshEvery)
        {
            m_IdleHeldRun = 0;
            return false;
        }
        ++m_IdleHeldTotal;
        return true;
    }

    void ViewportPanel::RenderView(Timestep ts, bool updateScene)
    {
        m_RenderedSelectionKey = SelectionKey();
        const uint32_t width = static_cast<uint32_t>(m_ViewportSize.x);
        const uint32_t height = static_cast<uint32_t>(m_ViewportSize.y);

        // 1. Draw the scene into this view's HDR target (with the view-specific draw mode). If the grid was drawn over the final image
        // last frame, the opaque draws are recorded: the part of the grid behind the objects is found from them with exact depth (355)
        m_PostStack.SetWantDepthReplay(m_GridComposited);
        m_PostStack.SetNeedHDR(m_Shading == ViewportShading::PathTracing && !m_EditorCamera.Is2D());
        {
            CQ_PROFILE_SAMPLE("SceneView.BeginScene", Rendering);
            m_PostStack.BeginScene(width, height);
        }
        // The HDR pipeline is linear (the exact sRGB curve; it comes back one to one with LinearToSRGB at the output)
        // In the 2D view a plain grey background like the Unity Scene view; in 3D the environment's background colour (drawn over the sky)
        // With the Skybox off, the same Unity Scene grey in 3D too (it used to stay almost black)
        glm::vec3 bgSrgb = (m_EditorCamera.Is2D() || !m_ViewOptions.Skybox) ? Scene::EditorBackground2D()
                         : (m_Context ? m_Context->GetRenderSettings().Environment.BackgroundColor : glm::vec3(0.1f));
        glm::vec3 bg = m_PostStack.SceneClearColor(Math::SRGBToLinear(bgSrgb));
        RenderCommand::SetClearColor({ bg.r, bg.g, bg.b, 1.0f });
        RenderCommand::Clear();

        if (m_Context)
        {
            Renderer3D::DebugView debugView = Renderer3D::DebugView::Shaded;
            switch (m_Shading)
            {
                case ViewportShading::Unlit: debugView = Renderer3D::DebugView::Unlit; break;
                case ViewportShading::Normals: debugView = Renderer3D::DebugView::Normals; break;
                case ViewportShading::LightingOnly: debugView = Renderer3D::DebugView::LightingOnly; break;
                case ViewportShading::MetallicRoughness: debugView = Renderer3D::DebugView::MetallicRoughness; break;
                case ViewportShading::Metallic: debugView = Renderer3D::DebugView::Metallic; break;
                case ViewportShading::Roughness: debugView = Renderer3D::DebugView::Roughness; break;
                case ViewportShading::AmbientOcclusion: debugView = Renderer3D::DebugView::AmbientOcclusion; break;
                default: break;
            }
            Renderer3D::SetDebugView(debugView);
            Renderer3D::SetWireframe(m_Shading == ViewportShading::Wireframe);
            {
                // The grid, gizmo and display options go through TAA with the scene: a grid / gizmo line turned off stayed in the
                // history and faded slowly for a while. When an option changes the temporal history restarts (Realtime does not change
                // the image)
                const EditorViewOptions& a = m_AppliedViewOptions;
                const EditorViewOptions& b = m_ViewOptions;
                const bool changed = a.Grid != b.Grid || a.Gizmos != b.Gizmos || a.Skybox != b.Skybox || a.Fog != b.Fog || a.Shadows != b.Shadows
                                     || a.PostEffects != b.PostEffects || a.Sprites2D != b.Sprites2D || a.UI != b.UI || a.Colliders != b.Colliders
                                     || a.AllColliders != b.AllColliders || m_AppliedShading != m_Shading;
                if (changed && m_ViewOptionsApplied)
                    m_PostStack.ResetTemporalHistory();
                m_AppliedViewOptions = m_ViewOptions;
                m_AppliedShading = m_Shading;
                m_ViewOptionsApplied = true;
            }
            m_Context->SetEditorViewOptions(m_ViewOptions);
            {
                std::vector<uint32_t> selection;
                for (auto& e : EditorState::Get().GetSelectedEntities())
                    if (e && e.GetScene() == m_Context.get())
                        selection.push_back((uint32_t)e);
                // A deselected object: since the gizmo lines (the collider box, the light range ...) went through TAA with the scene,
                // they stayed in the history and faded as a thin white line on the object's edges in about a second
                for (uint32_t id : m_PrevSelection)
                    if (std::find(selection.begin(), selection.end(), id) == selection.end())
                        m_DeselectedGizmos.push_back({ id, 2 });
                m_PrevSelection = selection;
                m_Context->SetEditorSelection(std::move(selection));
            }

            {
                CQ_PROFILE_SAMPLE("SceneView.Scene", Rendering);
                if (updateScene)
                    m_Context->OnUpdateEditor(ts, m_EditorCamera, GetViewportBounds());
                else
                    m_Context->RenderEditorView(ts, m_EditorCamera, GetViewportBounds());
            }
            // In the first two frames after deselection the box of the object (and its gizmo) is reported to TAA as moving: the pixels
            // there are clipped tightly, the old gizmo line is removed from the history at once (the history of the rest of the image is
            // kept)
            for (auto it = m_DeselectedGizmos.begin(); updateScene && it != m_DeselectedGizmos.end();)
            {
                Entity e{ (entt::entity)it->first, m_Context.get() };
                if (e.IsValid() && e.HasComponent<TransformComponent>())
                {
                    glm::vec3 mn(-0.5f), mx(0.5f);
                    ScenePicking::GetLocalBounds(e, mn, mx);
                    const glm::mat4& world = e.GetComponent<TransformComponent>().WorldTransform;
                    glm::vec3 lo(1e30f), hi(-1e30f);
                    for (int k = 0; k < 8; ++k)
                    {
                        const glm::vec3 p = glm::vec3(world * glm::vec4((k & 1) ? mx.x : mn.x, (k & 2) ? mx.y : mn.y, (k & 4) ? mx.z : mn.z, 1.0f));
                        lo = glm::min(lo, p);
                        hi = glm::max(hi, p);
                    }
                    glm::vec3 ext = 0.5f * (hi - lo) * 1.1f + glm::vec3(0.1f);
                    float range = 0.0f;
                    if (e.HasComponent<PointLightComponent>()) range = std::max(range, e.GetComponent<PointLightComponent>().Range);
                    if (e.HasComponent<SpotLightComponent>()) range = std::max(range, e.GetComponent<SpotLightComponent>().Range);
                    ext = glm::max(ext, glm::vec3(range));
                    Renderer3D::MarkMovingBounds(0.5f * (lo + hi), ext);
                }
                if (--it->second <= 0)
                    it = m_DeselectedGizmos.erase(it);
                else
                    ++it;
            }

            // so the Game view is not affected
            Renderer3D::SetDebugView(Renderer3D::DebugView::Shaded);
            Renderer3D::SetWireframe(false);
        }

        {
            CQ_PROFILE_SAMPLE("SceneView.EndScene", Rendering);
            m_PostStack.EndScene();
        }

        // Path Tracing: the raster frame (the lights / environment / transforms were updated this frame) is replaced with the
        // ray-traced accumulation
        if (m_Context && m_Shading == ViewportShading::PathTracing && !m_EditorCamera.Is2D())
            PathTracer::Render(*m_Context, RenderCamera::FromEditorCamera(m_EditorCamera, width, height), m_PostStack.GetSceneColorTexture(),
                               m_PostStack.GetSceneDepthTexture());

        // 2. Post-processing (bloom, SSAO, tone mapping, colour, AA) -> the viewport framebuffer
        m_Framebuffer->Bind();
        RenderCommand::SetClearColor({ 0.1f, 0.1f, 0.1f, 1 });
        RenderCommand::Clear();
        m_Framebuffer->ClearAttachment(1, -1);

        // The Post Process Volumes are effective in the scene view too (by the editor camera's
        // position)
        PostProcessSettings post = m_Context ? PostProcessVolumes::Resolve(*m_Context, m_Context->GetRenderSettings().Post, m_EditorCamera.GetPosition()) : PostProcessSettings{};
        // In the debug views the effects other than tone mapping are misleading
        if (!m_ViewOptions.PostEffects || (m_Shading != ViewportShading::Shaded && m_Shading != ViewportShading::Wireframe &&
                                           m_Shading != ViewportShading::PathTracing))
            post.Enabled = false;
        if (m_Shading == ViewportShading::PathTracing)
        {
            // 315: Path Tracing is shown with the scene's exposure, tone mapper, colour grading and bloom as in Unreal; post-processing
            // used to be fully off, and the HDR image was clipped without tone mapping and came out washed out and overbright. The
            // screen-space effects ray tracing already computes (AO, reflections, GI) and the temporal AA / upscaling clashing with its own
            // accumulation are off. Volumetric clouds stay on: they are drawn only on sky pixels (raster depth at the far plane), and the
            // path tracer's background is the cloudless sky cube (Unreal's path tracer shows the clouds too)
            post.AntiAliasing = AntiAliasingMode::None;
            post.Upscaler = UpscalerMode::None;
            post.TemporalStability = false;
            post.AmbientOcclusion = false;
            post.ScreenSpaceReflections = false;
            post.ScreenSpaceGI = false;
            post.RayTracedGI = false;
            post.VolumetricFog = false;
            post.MotionBlur = false;
        }
        // 317: the Ambient Occlusion view shows the material AO x the screen-space AO (SSAO); it used to show only the material AO
        // texture (all white in templates without the texture). The scene's SSAO settings (radius, intensity, on / off) are used
        m_PostStack.SetAmbientOcclusionView(m_Shading == ViewportShading::AmbientOcclusion);
        // 363: debug views (Unlit, Normals, Lighting Only, Metallic / Roughness, Ambient Occlusion) keep the project's anti-aliasing and
        // upscaler; only their effects are off. With FXAA in their place the cubes' thin gaps flickered in the Ambient Occlusion view
        // while flying forward and back (the shaded view was steady)
        m_PostStack.SetDebugViewAntiAliasing(m_ViewOptions.PostEffects && m_Shading != ViewportShading::Shaded && m_Shading != ViewportShading::Wireframe &&
                                             m_Shading != ViewportShading::PathTracing);
        // Tone mapping is off only in a pure 2D scene; a visible sky (HDR) is always tone mapped. (In
        // an empty scene the sunny part of the sky was clipped and blew out to white.)
        const bool skyVisible = m_Context && !m_EditorCamera.Is2D() && m_ViewOptions.Skybox
                             && m_Context->GetRenderSettings().Environment.Sky != SkyMode::SolidColor;
        m_PostStack.Render(post, RenderCamera::FromEditorCamera(m_EditorCamera, width, height), TimeManager::GetTime(),
                           !m_Context || m_Context->HasRenderable3D() || skyVisible);

        // 3. Halo / Flare effect (if the sun is on screen)
        if (m_Context && m_ViewOptions.PostEffects && (m_Context->IsHaloEnabled() || m_Context->IsFlareEnabled()))
        {
            Entity sunSource = m_Context->GetSunSourceEntity();
            if (sunSource && sunSource.HasComponent<DirectionalLightComponent>())
            {
                auto& dirLight = sunSource.GetComponent<DirectionalLightComponent>();
                glm::vec3 lightDir = glm::normalize(dirLight.Direction);
                // A point toward the sun, very far from the camera
                glm::vec3 sunPoint = m_EditorCamera.GetPosition() - lightDir * 500.0f;
                glm::vec4 clip = m_EditorCamera.GetViewProjection() * glm::vec4(sunPoint, 1.0f);

                glm::vec2 screenPos(0.5f);
                bool lightVisible = false;
                if (clip.w > 0.0f)
                {
                    glm::vec3 ndc = glm::vec3(clip) / clip.w;
                    screenPos = glm::vec2(ndc.x * 0.5f + 0.5f, ndc.y * 0.5f + 0.5f);
                    lightVisible = screenPos.x >= -0.5f && screenPos.x <= 1.5f && screenPos.y >= -0.5f && screenPos.y <= 1.5f;
                }

                m_PostStack.ApplyHaloFlare(screenPos, dirLight.Color, lightVisible,
                                           m_Context->IsHaloEnabled(), m_Context->GetHaloTexture(), m_Context->GetHaloStrength(),
                                           m_Context->IsFlareEnabled(), m_Context->GetFlareStrength(),
                                           m_Context->GetFlareElements());
            }
        }

        // 4. With temporal anti-aliasing the 3D grid over the final image (like the Unity Scene grid / the Unreal editor primitives): going
        // into TAA it was reprojected with the motion of the photo / object in front of it and faded while the camera turned (273b). Not
        // drawn if the scene did not defer it this frame
        if (m_Context)
        {
            CQ_PROFILE_SAMPLE("SceneView.Grid", Rendering);
            const auto& spec = m_Framebuffer->GetSpecification();
            m_GridComposited = EditorGrid::RenderDeferred(m_Framebuffer->GetColorAttachmentRendererID(0), std::min(width, spec.Width),
                                                          std::min(height, spec.Height), m_PostStack.GetSceneDepthTexture(),
                                                          m_PostStack.GetObjectVelocityTexture(), &m_PostStack);
        }

        // 4a. The deferred editor lines (291 / 331): the collider / light / navigation gizmos and the debug lines after anti-aliasing and
        // tone mapping (like the Unity gizmos); the scene depth is copied into this buffer, the line behind objects is hidden
        if (m_Context && (DebugDraw::HasDeferred() || NavAgents::HasDeferredDebug()))
        {
            CQ_PROFILE_SAMPLE("SceneView.Lines", Rendering);
            const auto& spec = m_Framebuffer->GetSpecification();
            const uint32_t w = std::min(width, spec.Width), h = std::min(height, spec.Height);
            m_PostStack.CopySceneDepthTo(m_Framebuffer->GetRendererID(), w, h);
            m_Framebuffer->Bind();
            RenderCommand::SetViewport(0, 0, w, h);
            // The GL state is restored: with blending left on, the next frame's post-processing passes (the accumulation and composite
            // passes of SSR / ray-traced reflections) were drawn with blending, and the reflections vanished completely in the Viewport
            const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND);
            GLint depthFunc = GL_LESS, blendSrc = GL_ONE, blendDst = GL_ZERO, blendSrcA = GL_ONE, blendDstA = GL_ZERO;
            glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
            glGetIntegerv(GL_BLEND_SRC_RGB, &blendSrc);
            glGetIntegerv(GL_BLEND_DST_RGB, &blendDst);
            glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrcA);
            glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDstA);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            NavAgents::RenderDeferredDebug();
            // 365: the lines are compared with the scene depth with a slope margin (instead of the copied depth and
            // a fixed margin)
            DebugDraw::SetDeferredSceneDepth(m_PostStack.GetSceneDepthTexture(), glm::vec4(0.0f, 0.0f, (float)w, (float)h),
                                             RenderCamera::FromEditorCamera(m_EditorCamera, w, h).Projection);
            DebugDraw::RenderDeferred();
            glDepthFunc((GLenum)depthFunc);
            glBlendFuncSeparate((GLenum)blendSrc, (GLenum)blendDst, (GLenum)blendSrcA, (GLenum)blendDstA);
            if (depthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
            if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        }

        // 4b. Screen UI in Scene (274 / 294): after anti-aliasing and tone mapping (as in the Game view); the scene depth is copied into
        // this buffer, it stays behind the objects in front of the canvas
        if (m_Context && UISystem::HasDeferredEditorOverlay())
        {
            const auto& spec = m_Framebuffer->GetSpecification();
            const uint32_t w = std::min(width, spec.Width), h = std::min(height, spec.Height);
            m_PostStack.CopySceneDepthTo(m_Framebuffer->GetRendererID(), w, h);
            m_Framebuffer->Bind();
            RenderCommand::SetViewport(0, 0, w, h);
            UISystem::RenderDeferredEditorOverlay();
        }

        // 5. The light / camera icons over the final image (as in Unity): they do not go into TAA, they leave no trail
        // when growing / turning
        if (m_Context)
        {
            CQ_PROFILE_SAMPLE("SceneView.Icons", Rendering);
            RenderCommand::SetViewport(0, 0, width, height);
            m_Context->RenderEditorIcons(m_EditorCamera, GetViewportBounds());
        }

        m_Framebuffer->Unbind();
    }

    void ViewportPanel::OnImGuiRender()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ 0, 0 });
        SkipPanelBackground("Viewport");
        const bool visible = ImGui::Begin("Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        m_TabVisible = visible;

        if (!visible)
        {
            // The tab is hidden: no camera / selection input, no rendering. The pending size is cleared too: otherwise OnUpdate
            // applied it and drew the hidden view every frame (in Play with the Game tab in front the scene was drawn twice, the
            // FPS halved)
            m_ViewportFocused = false;
            EditorState::Get().SetViewportFocused(false);   // (a hidden Viewport does not take the tool keys: HandleKeyboardShortcuts)
            m_ViewportHovered = false;
            m_ImageHovered = false;
            m_ViewportSize = { 0.0f, 0.0f };
            if (!m_PlaceRoots.empty())
                ClearPlacementPreview(true);
            ImGui::End();
            return;
        }

        m_ViewportFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

        DrawToolbar();

        // The image area: below the toolbar
        ImVec2 imagePos = ImGui::GetCursorScreenPos();
        ImVec2 avail = ImGui::GetContentRegionAvail();
        glm::vec2 newViewportSize = { (float)(int)avail.x, (float)(int)avail.y };

        m_ViewportBounds[0] = { imagePos.x, imagePos.y };
        m_ViewportBounds[1] = { imagePos.x + newViewportSize.x, imagePos.y + newViewportSize.y };
        EditorState::Get().SetViewportBounds(m_ViewportBounds[0], m_ViewportBounds[1]);

        // If the panel size changed (while the window grows and the layout settles at startup, when the tab becomes visible, while
        // resizing by hand) the scene is redrawn at once at the new size in this ImGui frame: the shown image is always the panel's size.
        // The new size used to wait for the next frame, and in between the old frame showed stretched (196) or a dark area showed in the
        // slow first frames of the startup (238)
        // Start-up (dock layout not built yet): no draw at the floating windows' sizes, they are never shown (StartupHold.h)
        const bool validSize = newViewportSize.x > 0.0f && newViewportSize.y > 0.0f && !StartupHold::Active();
        if (validSize && newViewportSize != m_ViewportSize)
        {
            ApplyViewportSize(newViewportSize);
            RenderViewWarm(Timestep(0.0f), false);
        }
        if (m_ViewportSize.x > 0.0f && m_ViewportSize.y > 0.0f)
        {
            uint64_t textureID = m_Framebuffer->GetColorAttachmentRendererID(0);
            PanelImage((ImTextureID)textureID, m_ViewportSize, ImVec2{ m_ViewportSize.x, m_ViewportSize.y });
            m_ImageHovered = ImGui::IsItemHovered();
            for (int b = 0; b < 3; ++b)
            {
                if (ImGui::IsMouseClicked(b))
                    m_MouseDownInView[b] = m_ImageHovered;
                else if (!ImGui::IsMouseDown(b))
                    m_MouseDownInView[b] = false;
            }
            // A right click focuses the view too (Unity Scene): no need to left-click first to fly with WASD while
            // holding it
            if (m_ImageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                ImGui::SetWindowFocus();
            if (m_Shading == ViewportShading::PathTracing && !m_EditorCamera.Is2D())
            {
                // Accumulation state (Unreal: the sample count / limit)
                const auto& pt = PathTracer::GetSettings();
                char info[160];
                const int spp = PathTracer::GetSampleCount();
                snprintf(info, sizeof(info), "Path Tracing  %d / %d samples%s  |  %d triangles  |  %d bounces", spp, pt.MaxSamples,
                         spp >= pt.MaxSamples ? " (converged)" : "", PathTracer::GetTriangleCount(), pt.MaxBounces);
                const ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
                const ImVec2 sz = ImGui::CalcTextSize(info);
                const ImVec2 pos(mn.x + 10.0f, mx.y - sz.y - 12.0f);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(ImVec2(pos.x - 6.0f, pos.y - 4.0f), ImVec2(pos.x + sz.x + 6.0f, pos.y + sz.y + 4.0f), IM_COL32(0, 0, 0, 150), 4.0f);
                dl->AddText(pos, IM_COL32(235, 235, 235, 255), info);
            }
            // Drop from the Content Browser into the scene: a prefab / model / sprite / sound (at the point where the
            // mouse ray meets the ground)
            if (ImGui::BeginDragDropTarget())
            {
                const ImVec2 imgMin = ImGui::GetItemRectMin();
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                {
                    std::string path((const char*)payload->Data, payload->DataSize - 1);
                    // Material / physics material: assigned to the object under the mouse (Unity: drag the material
                    // onto the object)
                    if (AssetActions::IsAppliedToEntity(path))
                    {
                        if (Entity hit = PickAt(ImGui::GetMousePos()))
                            if (AssetActions::ApplyToEntity(hit, path) && m_SelectionCallback)
                                m_SelectionCallback(hit, false);
                        ImGui::EndDragDropTarget();
                        goto dropDone;
                    }
                    glm::vec3 drop = DropPointOnGround(glm::vec2(ImGui::GetMousePos().x - imgMin.x, ImGui::GetMousePos().y - imgMin.y));
                    // Script: added to the selected object; the others as a new object at the drop
                    // point
                    Entity selected = EditorState::Get().GetSelectedEntity();
                    Entity target = Scripting::ScriptRuntimes::IsScriptFile(path) && selected ? selected : Entity{};
                    Entity created = m_Context ? AssetActions::SpawnFromAsset(m_Context.get(), path, target, target ? nullptr : &drop) : Entity{};
                    if (created && m_SelectionCallback)
                        m_SelectionCallback(created, false);
                }
                // Content Browser > arrow: a slice of the image
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_SPRITE"))
                {
                    const std::string path((const char*)payload->Data);
                    const std::string slice((const char*)payload->Data + path.size() + 1);
                    glm::vec3 drop = DropPointOnGround(glm::vec2(ImGui::GetMousePos().x - imgMin.x, ImGui::GetMousePos().y - imgMin.y));
                    Entity created = m_Context ? AssetActions::SpawnFromAsset(m_Context.get(), path, Entity{}, &drop, slice) : Entity{};
                    if (created && m_SelectionCallback)
                        m_SelectionCallback(created, false);
                }
                // From the Create menu (like Unreal Place Actors): while dragging the preview sits on the surface under the cursor, it
                // is placed on release
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CQ_CREATE_ENTRY",
                        ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect))
                    UpdatePlacementDrag(std::string((const char*)payload->Data), ImGui::GetMousePos(), payload->IsDelivery());
                ImGui::EndDragDropTarget();
            }
        dropDone:;
            // The drag left the view or ended without a drop: the preview is removed (in Unreal it disappears when leaving the
            // view too)
            if (!m_PlaceRoots.empty() && ImGui::GetFrameCount() - m_PlaceSeenFrame > 1)
                ClearPlacementPreview(true);
            // 277: if the selection changed after the scene was drawn this frame (a photo / model dropped from the Content Browser,
            // an object created from the menu, duplicated or deleted) the image is redrawn in the same frame: the gizmo and the
            // object show in the same frame
            if (SelectionKey() != m_RenderedSelectionKey)
                RenderViewWarm(Timestep(0.0f), false);
        }
        else
        {
            m_ImageHovered = false;
            // No image in the first frames (size not known yet): an empty item ends the toolbar's cursor move, otherwise ImGui
            // reports "Code uses SetCursorPos()/SetCursorScreenPos() to extend window/parent boundaries"
            ImGui::Dummy(ImVec2(0.0f, 0.0f));
        }
        m_ViewportHovered = m_ImageHovered;
        EditorState::Get().SetViewportHovered(m_ViewportHovered);
        EditorState::Get().SetViewportFocused(m_ViewportFocused);

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(m_ViewportBounds[0].x, m_ViewportBounds[0].y,
                          m_ViewportBounds[1].x - m_ViewportBounds[0].x, m_ViewportBounds[1].y - m_ViewportBounds[0].y);

        DrawOverlays();

        // An external edit tool (the Terrain brush etc.)
        m_ToolConsumed = false;
        if (m_ToolHook && m_ViewportSize.x > 0.0f)
        {
            ImGuiIO& io = ImGui::GetIO();
            ViewportToolContext ctx;
            ctx.Hovered = m_ImageHovered && !ImGuizmo::IsViewManipulateHovered();
            float nx = (io.MousePos.x - m_ViewportBounds[0].x) / m_ViewportSize.x * 2.0f - 1.0f;
            float ny = 1.0f - (io.MousePos.y - m_ViewportBounds[0].y) / m_ViewportSize.y * 2.0f;
            glm::mat4 invVP = glm::inverse(m_EditorCamera.GetViewProjection());
            glm::vec4 n0 = invVP * glm::vec4(nx, ny, -1.0f, 1.0f), n1 = invVP * glm::vec4(nx, ny, 1.0f, 1.0f);
            if (std::abs(n0.w) > 1e-8f && std::abs(n1.w) > 1e-8f)
            {
                ctx.RayOrigin = glm::vec3(n0) / n0.w;
                ctx.RayDirection = glm::normalize(glm::vec3(n1) / n1.w - ctx.RayOrigin);
            }
            ctx.MouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Left) && !io.KeyAlt;
            ctx.MouseClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.KeyAlt;
            ctx.MouseReleased = ImGui::IsMouseReleased(ImGuiMouseButton_Left);
            ctx.Shift = io.KeyShift;
            ctx.Ctrl = io.KeyCtrl;
            ctx.DeltaTime = io.DeltaTime;
            ctx.DrawList = ImGui::GetWindowDrawList();
            const glm::mat4 vp = m_EditorCamera.GetViewProjection();
            const glm::vec2 b0 = m_ViewportBounds[0], size = m_ViewportSize;
            ctx.WorldToScreen = [vp, b0, size](const glm::vec3& w, ImVec2& out) {
                glm::vec4 c = vp * glm::vec4(w, 1.0f);
                if (c.w <= 1e-4f)
                    return false;
                glm::vec3 ndc = glm::vec3(c) / c.w;
                out = ImVec2(b0.x + (ndc.x * 0.5f + 0.5f) * size.x, b0.y + (1.0f - (ndc.y * 0.5f + 0.5f)) * size.y);
                return true;
            };
            ctx.ViewportMin = ImVec2(m_ViewportBounds[0].x, m_ViewportBounds[0].y);
            ctx.ViewportMax = ImVec2(m_ViewportBounds[1].x, m_ViewportBounds[1].y);
            ctx.DrawList->PushClipRect(ImVec2(m_ViewportBounds[0].x, m_ViewportBounds[0].y), ImVec2(m_ViewportBounds[1].x, m_ViewportBounds[1].y), true);
            m_ToolConsumed = m_ToolHook(ctx);
            ctx.DrawList->PopClipRect();
        }

        if (!m_ToolConsumed)
        {
            DrawGizmo();
            HandlePicking();
            UpdateSurfaceDrag();
            Handle2DDrag();
        }
        else
        {
            m_PickPending = false;
        }
        DrawViewCube();

        // Shortcut: F = frame the selection
        if (m_ViewportFocused && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false) &&
            !ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt)
            FrameSelected();

        // The Stats overlay (fixed at the top left of the image, collapsible)
        if (m_StatsPanel && m_ShowStats && *m_ShowStats && m_ViewportSize.x > 120.0f)
        {
            if (m_Context)
                m_StatsPanel->SetEntityCount((uint32_t)m_Context->m_Registry.view<IDComponent>().size());
            m_StatsPanel->DrawOverlay("##SceneStats", ImVec2(imagePos.x + 8.0f, imagePos.y + 8.0f), false, m_StatsExpanded,
                                      m_ViewportSize.y - 16.0f);
        }

        ImGui::End();
    }

    // ------------------------------------------------------------------ Toolbar

    void ViewportPanel::DrawToolbar()
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        dl->AddRectFilled(start, ImVec2(start.x + width, start.y + kToolbarHeight), ImGui::GetColorU32(ImGuiCol_MenuBarBg));
        dl->AddLine(ImVec2(start.x, start.y + kToolbarHeight - 1.0f), ImVec2(start.x + width, start.y + kToolbarHeight - 1.0f),
                    ImGui::GetColorU32(ImGuiCol_Border));

        ImGui::SetCursorScreenPos(ImVec2(start.x + 6.0f, start.y + 3.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(3.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);

        // ---- Shading mode
        {
            char label[96];
            snprintf(label, sizeof(label), "%s %s  " ICON_FA_CARET_DOWN, ShadingIcon(m_Shading), GetShadingName(m_Shading));
            if (ToolbarButton(label, false, "Draw Mode"))
                ImGui::OpenPopup("##ShadingPopup");
            if (ImGui::BeginPopup("##ShadingPopup"))
            {
                ImGui::TextDisabled("Shading Mode");
                static const ViewportShading kOrder[] = { ViewportShading::Shaded, ViewportShading::Wireframe, ViewportShading::PathTracing,
                                                          ViewportShading::Unlit, ViewportShading::Normals, ViewportShading::LightingOnly,
                                                          ViewportShading::MetallicRoughness, ViewportShading::Metallic, ViewportShading::Roughness,
                                                          ViewportShading::AmbientOcclusion };
                static_assert(sizeof(kOrder) / sizeof(kOrder[0]) == (size_t)ViewportShading::Count, "every shading mode in the menu");
                for (int i = 0; i < (int)ViewportShading::Count; ++i)
                {
                    auto mode = kOrder[i];
                    if (i == 3)
                    {
                        ImGui::Separator();
                        ImGui::TextDisabled("Debug Views");
                    }
                    char item[96];
                    snprintf(item, sizeof(item), "%s  %s", ShadingIcon(mode), GetShadingName(mode));
                    if (ImGui::MenuItem(item, nullptr, m_Shading == mode))
                        m_Shading = mode;
                }
                if (m_Shading == ViewportShading::PathTracing)
                {
                    // Unreal Post Process > Path Tracing settings
                    ImGui::Separator();
                    ImGui::TextDisabled("Path Tracing");
                    auto& pt = PathTracer::GetSettings();
                    ImGui::SetNextItemWidth(160.0f);
                    ImGui::SliderInt("Max Bounces", &pt.MaxBounces, 0, 32);
                    ImGui::SetNextItemWidth(160.0f);
                    ImGui::DragInt("Samples Per Pixel", &pt.MaxSamples, 16.0f, 1, 65536);
                    ImGui::SetNextItemWidth(160.0f);
                    ImGui::SliderInt("Samples Per Frame", &pt.SamplesPerFrame, 1, 16);
                    ImGui::SetNextItemWidth(160.0f);
                    ImGui::DragFloat("Max Path Intensity", &pt.MaxPathIntensity, 0.5f, 0.01f, 10000.0f, "%.1f");
                    ImGui::Checkbox("Temporal Accumulation", &pt.TemporalAccumulation);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Keep accumulated samples while the camera moves (reprojected to the new view) instead of restarting");
                    if (ImGui::Button(ICON_FA_ROTATE "  Restart Accumulation"))
                        PathTracer::Reset();
                }
                ImGui::EndPopup();
            }
        }

        ToolbarSeparator();

        // ---- 2D / 3D
        {
            const bool is2D = m_EditorCamera.Is2D();
            if (ToolbarButton(is2D ? "2D" : "3D", is2D, is2D ? "Switch to 3D view" : "Switch to 2D view", 34.0f))
                m_EditorCamera.SetCameraMode(is2D ? EditorCameraMode::Perspective3D : EditorCameraMode::Orthographic2D);
        }

        // ---- Effects (sky, fog, shadows, post-processing)
        {
            ImGui::SameLine();
            bool anyEffect = m_ViewOptions.Skybox || m_ViewOptions.Fog || m_ViewOptions.PostEffects;
            if (ToolbarButton(ICON_FA_WAND_MAGIC_SPARKLES, anyEffect, "Toggle skybox, fog and post-processing"))
            {
                bool on = !anyEffect;
                m_ViewOptions.Skybox = m_ViewOptions.Fog = m_ViewOptions.PostEffects = on;
            }
            if (DropdownArrow("fx", "Scene view effects"))
                ImGui::OpenPopup("##EffectsPopup");
            if (ImGui::BeginPopup("##EffectsPopup"))
            {
                ImGui::TextDisabled("Scene View Effects");
                ImGui::Checkbox("Skybox", &m_ViewOptions.Skybox);
                ImGui::Checkbox("Fog", &m_ViewOptions.Fog);
                ImGui::Checkbox("Shadows", &m_ViewOptions.Shadows);
                ImGui::Checkbox("Post Processing", &m_ViewOptions.PostEffects);
                ImGui::Checkbox("2D Sprites / Text", &m_ViewOptions.Sprites2D);
                // 199: HUD (screen-space) canvases are designed in the UI Editor; whoever wants can see them in the
                // scene view too (world-space canvases are always in the scene)
                ImGui::Checkbox("Screen UI in Scene", &m_ViewOptions.ScreenUIInScene);
                ImGui::Separator();
                ImGui::Checkbox("Realtime (Always Refresh)", &m_ViewOptions.Realtime);
                if (ImGui::Checkbox("Idle Hold", &m_IdleHoldEnabled))
                    SetIdleHold(m_IdleHoldEnabled);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("While nothing changes (camera, selection, edits, input) the Scene view keeps its last image instead of drawing the\nscene again every frame: the editor stays smooth on a slow graphics card. Any change draws again at once.");
                ImGui::EndPopup();
            }
        }

        // ---- Realtime: all effects (particles, animated materials) live in the editor
        {
            ImGui::SameLine();
            if (ToolbarButton(ICON_FA_CLOCK " Realtime##RealtimeToggle", m_ViewOptions.Realtime,
                              "Realtime: play all particle systems and time-based materials in the Scene view.\n"
                              "Off: only the selected particle system is previewed (Unity behaviour)."))
                m_ViewOptions.Realtime = !m_ViewOptions.Realtime;
        }

        // ---- Audio
        {
            ImGui::SameLine();
            if (ToolbarButton(m_AudioMuted ? ICON_FA_VOLUME_XMARK : ICON_FA_VOLUME_HIGH, !m_AudioMuted, m_AudioMuted ? "Unmute audio" : "Mute audio"))
            {
                m_AudioMuted = !m_AudioMuted;
                auto& audio = AudioEngine::Get();
                if (m_AudioMuted)
                {
                    m_SavedMasterVolume = audio.GetMasterVolume();
                    audio.SetMasterVolume(0.0f);
                }
                else
                {
                    audio.SetMasterVolume(m_SavedMasterVolume > 0.0f ? m_SavedMasterVolume : 1.0f);
                }
            }
        }

        ToolbarSeparator();

        // ---- Gizmos
        {
            if (ToolbarButton(ICON_FA_LOCATION_CROSSHAIRS " Gizmos", m_ViewOptions.Gizmos, "Toggle gizmos"))
                m_ViewOptions.Gizmos = !m_ViewOptions.Gizmos;
            if (DropdownArrow("gizmos", "Gizmo settings"))
                ImGui::OpenPopup("##GizmosPopup");
            if (ImGui::BeginPopup("##GizmosPopup"))
            {
                ImGui::TextDisabled("Gizmos");
                ImGui::Checkbox("Light & Camera Icons", &m_ViewOptions.Gizmos);
                ImGui::Checkbox("Selection Outline", &m_ShowSelectionOutline);
                ImGui::Checkbox("Canvas Bounds", &m_ShowCanvasBounds);
                ImGui::Checkbox("Orientation Cube", &m_ShowViewCube);
                ImGui::Separator();
                ImGui::TextDisabled("Physics");
                ImGui::Checkbox("Selected Colliders & Joints", &m_ViewOptions.Colliders);
                ImGui::Checkbox("All Colliders", &m_ViewOptions.AllColliders);
                ImGui::EndPopup();
            }
        }

        // ---- Grid
        {
            ImGui::SameLine();
            if (ToolbarButton(ICON_FA_BORDER_ALL, m_ViewOptions.Grid, "Toggle grid"))
                m_ViewOptions.Grid = !m_ViewOptions.Grid;
            if (DropdownArrow("grid", "Grid settings"))
                ImGui::OpenPopup("##GridPopup");
            if (ImGui::BeginPopup("##GridPopup"))
            {
                auto& grid = EditorGrid::Settings();
                ImGui::TextDisabled("Grid");
                ImGui::Checkbox("Show Grid", &m_ViewOptions.Grid);
                ImGui::SetNextItemWidth(160.0f);
                ImGui::DragFloat("Cell Size", &grid.BaseSize, 0.01f, 0.01f, 1000.0f, "%.2f");
                ImGui::SetNextItemWidth(160.0f);
                ImGui::SliderFloat("Opacity", &grid.Opacity, 0.0f, 1.0f, "%.2f");
                ImGui::SetNextItemWidth(160.0f);
                ImGui::DragFloat("Fade Distance", &grid.FadeDistance, 1.0f, 0.0f, 100000.0f, grid.FadeDistance <= 0.0f ? "Auto" : "%.0f");
                ImGui::SetNextItemWidth(160.0f);
                ImGui::ColorEdit3("Minor Lines", &grid.MinorColor.x, ImGuiColorEditFlags_NoInputs);
                ImGui::SameLine();
                ImGui::ColorEdit3("Major Lines", &grid.MajorColor.x, ImGuiColorEditFlags_NoInputs);
                if (ImGui::Button("Match Snap Value"))
                    grid.BaseSize = std::max(0.01f, EditorState::Get().GetSnapValue());
                ImGui::SameLine();
                if (ImGui::Button("Reset"))
                    grid = EditorGridSettings{};
                ImGui::EndPopup();
            }
        }

        // ---- Camera
        {
            ImGui::SameLine();
            if (ToolbarButton(ICON_FA_VIDEO, false, "Scene camera settings"))
                ImGui::OpenPopup("##CameraPopup");
            if (ImGui::BeginPopup("##CameraPopup"))
            {
                ImGui::TextDisabled("Scene Camera");
                float fov = m_EditorCamera.GetFOV();
                ImGui::SetNextItemWidth(170.0f);
                if (ImGui::SliderFloat("Field of View", &fov, 10.0f, 120.0f, "%.0f deg"))
                    m_EditorCamera.SetFOV(fov);
                float clip[2] = { m_EditorCamera.GetNearClip(), m_EditorCamera.GetFarClip() };
                ImGui::SetNextItemWidth(170.0f);
                if (ImGui::DragFloat2("Clipping (Near/Far)", clip, 0.05f, 0.001f, 1000000.0f, "%.3f"))
                {
                    clip[0] = std::max(0.001f, clip[0]);
                    clip[1] = std::max(clip[0] + 0.01f, clip[1]);
                    m_EditorCamera.SetClipPlanes(clip[0], clip[1]);
                }
                if (m_EditorCamera.Is2D())
                {
                    float ortho = m_EditorCamera.GetOrthographicSize();
                    ImGui::SetNextItemWidth(170.0f);
                    if (ImGui::DragFloat("Orthographic Size", &ortho, 0.1f, 0.01f, 100000.0f))
                        m_EditorCamera.SetOrthographicSize(std::max(0.01f, ortho));
                }
                else
                {
                    float dist = m_EditorCamera.GetDistance();
                    ImGui::SetNextItemWidth(170.0f);
                    if (ImGui::DragFloat("Orbit Distance", &dist, 0.1f, 0.05f, 100000.0f))
                        m_EditorCamera.SetDistance(std::max(0.05f, dist));
                }
                ImGui::Separator();
                if (ImGui::MenuItem(ICON_FA_CROSSHAIRS "  Frame Selected", "F"))
                    FrameSelected();
                if (ImGui::MenuItem(ICON_FA_HOUSE "  Reset View"))
                {
                    m_EditorCamera.SetFocalPoint(glm::vec3(0.0f));
                    m_EditorCamera.SetDistance(10.0f);
                    m_EditorCamera.SetPitch(0.5235987f);
                    m_EditorCamera.SetYaw(0.7853981f);
                    m_EditorCamera.SetOrthographicSize(10.0f);
                }
                if (!m_EditorCamera.Is2D())
                {
                    ImGui::Separator();
                    ImGui::TextDisabled("Align View");
                    struct { const char* Name; float Pitch, Yaw; } views[] = {
                        { "Top", 1.5697963f, 0.0f }, { "Bottom", -1.5697963f, 0.0f },
                        { "Front", 0.0f, 0.0f }, { "Back", 0.0f, 3.14159265f },
                        { "Right", 0.0f, -1.5707963f }, { "Left", 0.0f, 1.5707963f },
                    };
                    for (int i = 0; i < 6; ++i)
                    {
                        if (i % 2) ImGui::SameLine();
                        if (ImGui::Button(views[i].Name, ImVec2(80.0f, 0.0f)))
                        {
                            m_EditorCamera.SetPitch(views[i].Pitch);
                            m_EditorCamera.SetYaw(views[i].Yaw);
                        }
                    }
                }
                ImGui::EndPopup();
            }
        }

        // ---- Middle: the game resolution (the Canvas frame is drawn by this ratio)
        {
            auto& gv = GameViewSettings::Get();
            const char* current = gv.Current().Name.c_str();
            const float comboW = std::clamp(ImGui::CalcTextSize(current).x + 56.0f, 150.0f, 230.0f);
            const float centerX = start.x + (width - comboW) * 0.5f;
            ImGui::SameLine();
            if (ImGui::GetCursorScreenPos().x < centerX)
                ImGui::SetCursorScreenPos(ImVec2(centerX, ImGui::GetCursorScreenPos().y));
            ImGui::SetNextItemWidth(comboW);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 5.0f));
            if (ImGui::BeginCombo("##Resolution", (std::string(ICON_FA_DISPLAY "  ") + current).c_str()))
            {
                for (int i = 0; i < (int)gv.Presets.size(); ++i)
                {
                    if (i == 5) ImGui::Separator();
                    if (ImGui::Selectable(gv.Presets[(size_t)i].Name.c_str(), gv.Selected == i))
                        gv.Selected = i;
                }
                ImGui::EndCombo();
            }
            ImGui::PopStyleVar();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("Game resolution / aspect (also used by the Game view and Canvas frame)");
        }

        // ---- Right: stats, framing
        {
            const float rightW = 2.0f * (kToolbarHeight + 2.0f) + 8.0f;
            ImGui::SameLine();
            float x = start.x + width - rightW;
            if (ImGui::GetCursorScreenPos().x < x)
                ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y));
            if (ToolbarButton(ICON_FA_CROSSHAIRS, false, "Frame Selected (F)", kToolbarHeight - 2.0f))
                FrameSelected();
            ImGui::SameLine();
            bool statsOn = m_ShowStats && *m_ShowStats;
            if (ToolbarButton(ICON_FA_CHART_SIMPLE, statsOn, "Statistics overlay", kToolbarHeight - 2.0f) && m_ShowStats)
                *m_ShowStats = !*m_ShowStats;
        }

        ImGui::PopStyleVar(2);
        ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + kToolbarHeight));
    }

    // ------------------------------------------------------------------ Layers

    void ViewportPanel::DrawWorldLine(ImDrawList* drawList, const glm::vec3& a, const glm::vec3& b, ImU32 color, float thickness) const
    {
        const glm::mat4 viewProj = m_EditorCamera.GetViewProjection();
        glm::vec4 p1 = viewProj * glm::vec4(a, 1.0f);
        glm::vec4 p2 = viewProj * glm::vec4(b, 1.0f);

        // Near plane clipping
        const float nearW = 0.001f;
        if (p1.w < nearW && p2.w < nearW)
            return;
        if (p1.w < nearW || p2.w < nearW)
        {
            float t = (p1.w - nearW) / (p1.w - p2.w);
            glm::vec4 hit = p1 + t * (p2 - p1);
            if (p1.w < nearW) p1 = hit; else p2 = hit;
        }

        auto toScreen = [&](const glm::vec4& p) {
            glm::vec3 ndc = glm::vec3(p) / p.w;
            return ImVec2(m_ViewportBounds[0].x + (ndc.x * 0.5f + 0.5f) * m_ViewportSize.x,
                          m_ViewportBounds[0].y + (1.0f - (ndc.y * 0.5f + 0.5f)) * m_ViewportSize.y);
        };
        drawList->AddLine(toScreen(p1), toScreen(p2), color, thickness);
    }

    void ViewportPanel::DrawOverlays()
    {
        if (!m_Context || m_ViewportSize.x <= 0.0f)
            return;

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(ImVec2(m_ViewportBounds[0].x, m_ViewportBounds[0].y), ImVec2(m_ViewportBounds[1].x, m_ViewportBounds[1].y), true);
        if (m_ShowCanvasBounds && m_ViewOptions.Gizmos)
            DrawCanvasBounds(drawList);
        if (m_ShowSelectionOutline)
            DrawSelectionOutline(drawList);
        drawList->PopClipRect();
    }

    void ViewportPanel::DrawCanvasBounds(ImDrawList* drawList)
    {
        // The Canvas frame: by the Game view resolution (the same scale as UISystem)
        const glm::vec2 screen = m_Context->GetUIScreenSize();
        auto canvasView = m_Context->m_Registry.view<CanvasComponent, TransformComponent>();
        for (auto entity : canvasView)
        {
            Entity canvas{ entity, m_Context.get() };
            glm::vec2 size = UISystem::GetCanvasSize(canvas, screen);
            glm::mat4 m = UISystem::GetCanvasWorldMatrix(canvas, screen);
            glm::vec3 c[4] = { glm::vec3(m * glm::vec4(0, 0, 0, 1)), glm::vec3(m * glm::vec4(size.x, 0, 0, 1)),
                               glm::vec3(m * glm::vec4(size.x, size.y, 0, 1)), glm::vec3(m * glm::vec4(0, size.y, 0, 1)) };
            for (int i = 0; i < 4; ++i)
                DrawWorldLine(drawList, c[i], c[(i + 1) % 4], IM_COL32(60, 230, 90, 210), 2.0f);
        }
    }

    namespace
    {
        // Douglas-Peucker (a closed polygon): points deviating less than eps pixels are dropped
        std::vector<glm::vec2> SimplifyClosed(const std::vector<glm::vec2>& loop, float eps)
        {
            if (loop.size() < 8)
                return loop;
            size_t far = 0;
            float best = -1.0f;
            for (size_t i = 1; i < loop.size(); ++i)
            {
                const float d = glm::distance(loop[0], loop[i]);
                if (d > best) { best = d; far = i; }
            }
            std::vector<glm::vec2> open = loop;
            open.push_back(loop[0]);
            std::vector<char> keep(open.size(), 0);
            keep[0] = keep[far] = keep[open.size() - 1] = 1;
            std::vector<std::pair<size_t, size_t>> stack = { { 0, far }, { far, open.size() - 1 } };
            while (!stack.empty())
            {
                const auto [i0, i1] = stack.back();
                stack.pop_back();
                if (i1 <= i0 + 1)
                    continue;
                const glm::vec2 a = open[i0], ab = open[i1] - a;
                const float len2 = glm::dot(ab, ab);
                size_t worst = i0;
                float worstD = -1.0f;
                for (size_t k = i0 + 1; k < i1; ++k)
                {
                    const glm::vec2 ap = open[k] - a;
                    const float t = len2 > 1e-12f ? glm::clamp(glm::dot(ap, ab) / len2, 0.0f, 1.0f) : 0.0f;
                    const float d = glm::length(ap - ab * t);
                    if (d > worstD) { worstD = d; worst = k; }
                }
                if (worstD > eps)
                {
                    keep[worst] = 1;
                    stack.push_back({ i0, worst });
                    stack.push_back({ worst, i1 });
                }
            }
            std::vector<glm::vec2> out;
            for (size_t i = 0; i + 1 < open.size(); ++i)
                if (keep[i])
                    out.push_back(open[i]);
            return out.size() >= 3 ? out : loop;
        }

        // A smooth outline for the selection line: the iso-curve of the alpha field (marching squares, linear interpolation between the pixel
        // centres). The pixel edges used to be reduced to straight segments with a ~3.5-pixel error: on a round sprite (a capsule) the line
        // cut the curve as an angular polygon. The points are in pixels relative to the slice's bottom-left corner (like GenerateOutline)
        std::vector<std::vector<glm::vec2>> SmoothSpriteOutline(const uint8_t* rgba, int width, int height, const glm::vec4& rect)
        {
            std::vector<std::vector<glm::vec2>> result;
            const int x0 = std::clamp((int)rect.x, 0, width), y0 = std::clamp((int)rect.y, 0, height);
            const int w = std::min((int)rect.z, width - x0), h = std::min((int)rect.w, height - y0);
            if (!rgba || w <= 0 || h <= 0)
                return result;
            // Grid: the pixel centres + a row of empty space outside (so the curves close); gx -1..w, gy -1..h. y bottom
            // to top
            const int gw = w + 2, gh = h + 2;
            std::vector<float> a((size_t)gw * gh, 0.0f);
            float maxA = 0.0f;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const int row = height - 1 - (y0 + y);
                    const float v = rgba[((size_t)row * width + (x0 + x)) * 4 + 3] / 255.0f;
                    a[(size_t)(y + 1) * gw + (x + 1)] = v;
                    maxA = std::max(maxA, v);
                }
            // The visible edge: half the highest alpha (a shape comes out of a semi-transparent glow
            // sprite too)
            const float iso = std::max(0.5f * maxA, 8.0f / 255.0f);
            auto val = [&](int gx, int gy) { return a[(size_t)(gy + 1) * gw + (gx + 1)]; };
            auto pos = [](int gx, int gy) { return glm::vec2((float)gx + 0.5f, (float)gy + 0.5f); };
            // Edge ID: horizontal (gx, gy)-(gx+1, gy) even, vertical (gx, gy)-(gx, gy+1) odd
            auto edgeId = [&](int gx, int gy, bool vertical) { return ((int64_t)(gy + 1) * (gw + 1) + (gx + 1)) * 2 + (vertical ? 1 : 0); };
            std::unordered_map<int64_t, int64_t> next;      // exit edge -> entry edge (the inside on the left)
            std::unordered_map<int64_t, glm::vec2> point;   // the curve point on the edge
            for (int cy = -1; cy < h; ++cy)
                for (int cx = -1; cx < w; ++cx)
                {
                    // The corners counter-clockwise: bottom-left, bottom-right, top-right, top-left
                    const int gxs[4] = { cx, cx + 1, cx + 1, cx };
                    const int gys[4] = { cy, cy, cy + 1, cy + 1 };
                    float v[4];
                    bool in[4];
                    int count = 0;
                    for (int k = 0; k < 4; ++k)
                    {
                        v[k] = val(gxs[k], gys[k]);
                        in[k] = v[k] >= iso;
                        count += in[k] ? 1 : 0;
                    }
                    if (count == 0 || count == 4)
                        continue;
                    // Edge k: corner k -> corner k+1. Passing from inside to outside is an "exit",
                    // from outside to inside an "entry"
                    int64_t ids[4];
                    int exits[2], entries[2], ne = 0, nn = 0;
                    for (int k = 0; k < 4; ++k)
                    {
                        const int k1 = (k + 1) & 3;
                        const int ex = std::min(gxs[k], gxs[k1]), ey = std::min(gys[k], gys[k1]);
                        ids[k] = edgeId(ex, ey, gxs[k] == gxs[k1]);
                        if (in[k] == in[k1])
                            continue;
                        if (!point.count(ids[k]))
                        {
                            const float t = glm::clamp((iso - v[k]) / (v[k1] - v[k]), 0.0f, 1.0f);
                            glm::vec2 p = glm::mix(pos(gxs[k], gys[k]), pos(gxs[k1], gys[k1]), t);
                            point[ids[k]] = glm::clamp(p, glm::vec2(0.0f), glm::vec2((float)w, (float)h));
                        }
                        if (in[k]) exits[ne++] = k; else entries[nn++] = k;
                    }
                    if (ne == 1 && nn == 1)
                        next[ids[exits[0]]] = ids[entries[0]];
                    else if (ne == 2 && nn == 2)
                    {
                        // Saddle: if the middle is inside the exit connects to the next edge counter-clockwise, if outside to the
                        // previous edge
                        const bool centerIn = 0.25f * (v[0] + v[1] + v[2] + v[3]) >= iso;
                        for (int e = 0; e < 2; ++e)
                        {
                            const int k = exits[e];
                            next[ids[k]] = ids[centerIn ? ((k + 1) & 3) : ((k + 3) & 3)];
                        }
                    }
                }
            const float eps = std::max(0.3f, (float)std::max(w, h) / 2000.0f);
            while (!next.empty())
            {
                const int64_t start = next.begin()->first;
                std::vector<glm::vec2> loop;
                int64_t cur = start;
                const size_t limit = next.size() + 1;   // so records deleted while walking do not shrink the limit (a long outline was cut in half)
                size_t guard = 0;
                while (guard++ <= limit)
                {
                    auto it = next.find(cur);
                    if (it == next.end())
                        break;
                    loop.push_back(point[cur]);
                    const int64_t to = it->second;
                    next.erase(it);
                    cur = to;
                    if (cur == start)
                        break;
                }
                // The outer boundaries counter-clockwise (holes are skipped, like the old selection
                // outline)
                float area = 0.0f;
                for (size_t i = 0; i < loop.size(); ++i)
                {
                    const glm::vec2& p = loop[i];
                    const glm::vec2& q = loop[(i + 1) % loop.size()];
                    area += p.x * q.y - q.x * p.y;
                }
                if (loop.size() >= 3 && area > 0.0f)
                    result.push_back(SimplifyClosed(loop, eps));
            }
            return result;
        }

        // The sprite's visible shape (the non-transparent pixels, like the Unity selection frame): a smooth outline relative to
        // the slice, cached
        const std::vector<std::vector<glm::vec2>>* SpriteShapeOutline(const SpriteRendererComponent& sr, glm::vec4& rectOut)
        {
            if (!sr.Texture || sr.Texture->GetPath().empty() || sr.Texture->GetWidth() == 0 || sr.Texture->GetHeight() == 0)
                return nullptr;
            const glm::vec2 texSize((float)sr.Texture->GetWidth(), (float)sr.Texture->GetHeight());
            glm::vec4 rect = sr.Rect.z > 0.0f && sr.Rect.w > 0.0f ? sr.Rect : glm::vec4(0.0f, 0.0f, texSize.x, texSize.y);
            auto sheet = SpriteSheet::Get(sr.Texture->GetPath());
            const SpriteDef* def = sheet ? sheet->FindForSprite(sr.SpriteName, texSize) : nullptr;
            if (def && !sr.SpriteName.empty())
                rect = def->Rect;
            rectOut = rect;
            // If there is a Custom Outline (Sprite Editor), that shape
            if (def && !def->Outlines.empty() && (sr.Rect.z <= 0.0f || !sr.SpriteName.empty()))
                return &def->Outlines;
            struct Entry
            {
                std::filesystem::file_time_type Time{};
                std::vector<std::vector<glm::vec2>> Shapes;
            };
            static std::unordered_map<std::string, Entry> s_Cache;
            char key[96];
            snprintf(key, sizeof(key), "|%g|%g|%g|%g", rect.x, rect.y, rect.z, rect.w);
            const std::string path = SceneSerializer::ResolveAssetPath(sr.Texture->GetPath());
            const std::string cacheKey = path + key;
            std::error_code ec;
            const auto time = std::filesystem::last_write_time(path, ec);
            auto it = s_Cache.find(cacheKey);
            if (it != s_Cache.end() && it->second.Time == time)
                return &it->second.Shapes;
            Entry entry;
            entry.Time = time;
            const StbFlipScope stbFlip(false);
            int w = 0, h = 0, channels = 0;
            if (unsigned char* rgba = stbi_load(path.c_str(), &w, &h, &channels, 4))
            {
                // A smooth outline following the visible edge (round parts do not become an angular
                // polygon)
                entry.Shapes = SmoothSpriteOutline(rgba, w, h, rect);
                stbi_image_free(rgba);
            }
            return &(s_Cache[cacheKey] = std::move(entry)).Shapes;
        }
    }

    void ViewportPanel::DrawSelectionOutline(ImDrawList* drawList)
    {
        const auto& selected = EditorState::Get().GetSelectedEntities();
        for (size_t i = 0; i < selected.size(); ++i)
        {
            Entity e = selected[i];
            if (!e || !e.HasComponent<TransformComponent>())
                continue;
            const ImU32 shapeColor = i == 0 ? IM_COL32(255, 150, 30, 230) : IM_COL32(255, 200, 90, 170);
            // Sprite: the visible shape instead of the box (Unity). The box in Sliced / Tiled drawing
            // and if no shape comes out
            if (e.HasComponent<SpriteRendererComponent>())
            {
                const auto& sr = e.GetComponent<SpriteRendererComponent>();
                glm::vec2 smn, smx;
                glm::vec4 rect;
                const std::vector<std::vector<glm::vec2>>* shapes = nullptr;
                if (sr.DrawMode == SpriteDrawMode::Simple && Renderer2D::GetSpriteLocalBounds(sr, smn, smx))
                    shapes = SpriteShapeOutline(sr, rect);
                if (shapes && !shapes->empty())
                {
                    const glm::mat4& world = e.GetComponent<TransformComponent>().WorldTransform;
                    const glm::vec2 size(std::max(rect.z, 1.0f), std::max(rect.w, 1.0f));
                    auto toWorld = [&](const glm::vec2& px) {
                        glm::vec2 f = px / size;
                        if (sr.FlipX) f.x = 1.0f - f.x;
                        if (sr.FlipY) f.y = 1.0f - f.y;
                        return glm::vec3(world * glm::vec4(smn + (smx - smn) * f, 0.0f, 1.0f));
                    };
                    for (const auto& poly : *shapes)
                        for (size_t k = 0; k < poly.size(); ++k)
                            DrawWorldLine(drawList, toWorld(poly[k]), toWorld(poly[(k + 1) % poly.size()]), shapeColor, i == 0 ? 1.8f : 1.2f);
                    continue;
                }
            }
            glm::vec3 mn, mx;
            if (!ScenePicking::GetLocalBounds(e, mn, mx))
                continue;

            // Draw the local box with the world transform (a tight frame on rotated objects)
            const glm::mat4& world = e.GetComponent<TransformComponent>().WorldTransform;
            glm::vec3 corners[8];
            for (int k = 0; k < 8; ++k)
            {
                glm::vec3 local((k & 1) ? mx.x : mn.x, (k & 2) ? mx.y : mn.y, (k & 4) ? mx.z : mn.z);
                corners[k] = glm::vec3(world * glm::vec4(local, 1.0f));
            }
            const ImU32 color = i == 0 ? IM_COL32(255, 150, 30, 230) : IM_COL32(255, 200, 90, 170);
            static const int edges[12][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
            for (auto& edge : edges)
                DrawWorldLine(drawList, corners[edge[0]], corners[edge[1]], color, i == 0 ? 1.8f : 1.2f);
        }
    }

    // ------------------------------------------------------------------ Gizmo

    void ViewportPanel::DrawGizmo()
    {
        auto& selectedEntities = EditorState::Get().GetSelectedEntities();
        Entity primaryEntity = EditorState::Get().GetSelectedEntity();
        if (!m_Context || !primaryEntity || !primaryEntity.HasComponent<TransformComponent>() || m_GizmoType == -1)
            return;

        std::vector<Entity> selectedCopy(selectedEntities.begin(), selectedEntities.end());
        const bool is2D = m_EditorCamera.Is2D();
        ImGuizmo::SetOrthographic(is2D);
        // As in Unity / Unreal the move and scale arrows always point in the axis's positive direction (red = +X). By default ImGuizmo flipped
        // the arrow facing away from the camera and drew black dashes on it as a negative direction mark (black notches on the arrow); the plane
        // squares still move to the corner facing the camera as in Unity
        ImGuizmo::AllowArrowFlip(false);
        // Rect Tool: its own handles on a sprite in 2D; the move gizmo in the other cases
        int operation = m_GizmoType;
        if (operation == kGizmoRect)
        {
            if (is2D && primaryEntity.HasComponent<SpriteRendererComponent>())
                return;
            operation = ImGuizmo::TRANSLATE;
        }

        // A UI element: move only; the world delta is turned into AnchoredPosition
        if (primaryEntity.HasComponent<RectTransformComponent>())
        {
            glm::mat4 world = primaryEntity.GetComponent<TransformComponent>().WorldTransform;
            glm::mat4 before = world;
            glm::mat4 view = m_EditorCamera.GetViewMatrix(), proj = m_EditorCamera.GetProjectionMatrix();
            float snapValues[3] = { 1.0f, 1.0f, 1.0f };
            bool snap = EditorState::Get().IsSnapEnabled() != ImGui::GetIO().KeyCtrl;
            ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y, ImGuizmo::LOCAL,
                                 glm::value_ptr(world), nullptr, snap ? snapValues : nullptr);
            if (ImGuizmo::IsUsing())
            {
                // Absolute drag: the total displacement relative to the start position (no frame-by-frame
                // delta accumulates)
                if (!m_UIDragActive)
                {
                    m_UIDragActive = true;
                    m_UIDragStartWorld = glm::vec3(before[3]);
                    m_UIDragStartAnchors.clear();
                    for (auto& e : selectedCopy)
                        if (e && e.HasComponent<RectTransformComponent>())
                            m_UIDragStartAnchors.emplace_back((uint32_t)e, e.GetComponent<RectTransformComponent>().AnchoredPosition);
                }
                const glm::vec3 total = glm::vec3(world[3]) - m_UIDragStartWorld;
                for (auto& [id, start] : m_UIDragStartAnchors)
                {
                    Entity e{ (entt::entity)id, m_Context.get() };
                    if (!m_Context->m_Registry.valid((entt::entity)id) || !e.HasComponent<RectTransformComponent>())
                        continue;
                    e.GetComponent<RectTransformComponent>().AnchoredPosition = start;
                    UISystem::MoveElementWorld(e, total, m_Context->GetUIScreenSize());
                }
                primaryEntity.GetComponent<TransformComponent>().WorldTransform = world;
            }
            else
                m_UIDragActive = false;
            return;
        }

        auto& tc = primaryEntity.GetComponent<TransformComponent>();
        glm::mat4 oldLocalTransform = tc.GetTransform();

        // The gizmo is drawn in world space; the parent matrix
        glm::mat4 parentTransform = glm::mat4(1.0f);
        Entity parent = m_Context->GetEntityParent(primaryEntity);
        if (parent && parent.HasComponent<TransformComponent>())
            parentTransform = parent.GetComponent<TransformComponent>().WorldTransform;

        glm::mat4 transform = parentTransform * oldLocalTransform;
        glm::mat4 cameraProjection = m_EditorCamera.GetProjectionMatrix();
        glm::mat4 cameraView = m_EditorCamera.GetViewMatrix();

        // Snap: from the toolbar or while Ctrl is held
        auto& es = EditorState::Get();
        bool snap = es.IsSnapEnabled() != ImGui::GetIO().KeyCtrl;
        float snapValue = es.GetSnapValue();
        if (m_GizmoType == ImGuizmo::ROTATE)
            snapValue = 15.0f;
        float snapValues[3] = { snapValue, snapValue, snapValue };
        ImGuizmo::MODE mode = (es.GetGizmoMode() == GizmoMode::World && m_GizmoType != ImGuizmo::SCALE) ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
        // Liste 6 item 5: pressing the move gizmo's centre (Collide on) drags the object over the surfaces under the cursor, like
        // dragging the object itself; the gizmo is disabled while that drag lasts
        if (m_GizmoType == ImGuizmo::TRANSLATE && CanSurfaceDrag() && !m_SurfaceDrag && m_ImageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)
            && !ImGui::GetIO().KeyAlt && m_ViewportSize.x > 0.0f && m_ViewportSize.y > 0.0f)
        {
            const glm::vec4 c = cameraProjection * cameraView * glm::vec4(glm::vec3(transform[3]), 1.0f);
            if (c.w > 1e-6f)
            {
                const glm::vec2 ndc = glm::vec2(c) / c.w;
                const ImVec2 centre(m_ViewportBounds[0].x + (ndc.x * 0.5f + 0.5f) * m_ViewportSize.x,
                                    m_ViewportBounds[0].y + (0.5f - ndc.y * 0.5f) * m_ViewportSize.y);
                const ImVec2 mouse = ImGui::GetMousePos();
                if ((mouse.x - centre.x) * (mouse.x - centre.x) + (mouse.y - centre.y) * (mouse.y - centre.y) <= 10.0f * 10.0f)
                    BeginSurfaceDrag(primaryEntity);
            }
        }
        ImGuizmo::Manipulate(glm::value_ptr(cameraView), glm::value_ptr(cameraProjection),
                             (ImGuizmo::OPERATION)operation, mode, glm::value_ptr(transform), nullptr, snap ? snapValues : nullptr);

        if (!ImGuizmo::IsUsing())
            return;

        // Turn the world matrix into the local matrix
        glm::mat4 newLocalTransform = glm::inverse(parentTransform) * transform;

        glm::vec3 position, rotation, scale;
        ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(newLocalTransform), glm::value_ptr(position), glm::value_ptr(rotation), glm::value_ptr(scale));
        glm::vec3 oldPos, oldRot, oldScale;
        ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(oldLocalTransform), glm::value_ptr(oldPos), glm::value_ptr(oldRot), glm::value_ptr(oldScale));

        // Liste 6 item 5: with Collide on the move arrows / planes stop where the selection touches another object (it never goes into
        // the floor or another cube; objects already inside each other may move out)
        if (!is2D && (m_GizmoType == ImGuizmo::TRANSLATE || m_GizmoType == kGizmoRect) && EditorState::Get().IsCollisionsEnabled()
            && EditorState::Get().IsEditing())
        {
            const glm::vec3 worldDelta = glm::vec3(transform[3]) - glm::vec3((parentTransform * oldLocalTransform)[3]);
            const float t = CollisionMoveFraction(worldDelta);
            if (t < 1.0f)
                position = oldPos + (position - oldPos) * t;
        }
        glm::vec3 deltaPos = position - oldPos;
        glm::vec3 deltaRot = rotation - oldRot;
        glm::vec3 deltaScale = scale - oldScale;

        tc.Position = position;
        if (is2D)
        {
            tc.Position.z = oldPos.z;
            tc.Rotation = glm::vec3(0.0f, 0.0f, glm::radians(rotation.z));
        }
        else
        {
            tc.Rotation = glm::radians(rotation);
        }
        tc.Scale = scale;

        // The same delta to the other selected entities
        for (auto& entity : selectedCopy)
        {
            if (entity == primaryEntity || !entity || !entity.HasComponent<TransformComponent>())
                continue;
            auto& etc = entity.GetComponent<TransformComponent>();
            etc.Position += deltaPos;
            if (!is2D)
                etc.Rotation += glm::radians(deltaRot);
            else
                etc.Rotation.z += glm::radians(deltaRot.z);
            etc.Scale += deltaScale;
        }
    }

    void ViewportPanel::DrawViewCube()
    {
        if (!m_ShowViewCube || m_EditorCamera.Is2D() || m_ViewportSize.x < 200.0f || m_ViewportSize.y < 200.0f)
            return;

        const float size = 96.0f;
        ImVec2 pos(m_ViewportBounds[1].x - size - 8.0f, m_ViewportBounds[0].y + 8.0f);
        glm::mat4 view = m_EditorCamera.GetViewMatrix();
        const glm::mat4 before = view;
        ImGuizmo::ViewManipulate(glm::value_ptr(view), m_EditorCamera.GetDistance(), pos, ImVec2(size, size), 0x00000000);

        if (view == before)
            return;

        // Extract the camera angles from the new view matrix (EditorCamera: quat(-pitch, -yaw, 0))
        glm::mat4 camWorld = glm::inverse(view);
        glm::vec3 forward = glm::normalize(-glm::vec3(camWorld[2]));
        glm::vec3 position = glm::vec3(camWorld[3]);
        float pitch = std::asin(std::clamp(-forward.y, -1.0f, 1.0f));
        float yaw = -std::atan2(-forward.x, -forward.z);
        // When looking straight up / down the yaw is ambiguous; take it from the camera's right
        // vector
        if (std::abs(forward.y) > 0.9999f)
        {
            glm::vec3 right = glm::vec3(camWorld[0]);
            yaw = -std::atan2(-right.z, right.x);
        }
        pitch = std::clamp(pitch, -1.5697963f, 1.5697963f);

        glm::vec3 focal = position + forward * m_EditorCamera.GetDistance();
        m_EditorCamera.SetPitch(pitch);
        m_EditorCamera.SetYaw(yaw);
        m_EditorCamera.SetFocalPoint(focal);
    }

    // ------------------------------------------------------------------ Selection

    Entity ViewportPanel::PickAt(const ImVec2& screenPos)
    {
        if (!m_Context || m_ViewportSize.x <= 0.0f || m_ViewportSize.y <= 0.0f)
            return {};

        float nx = (screenPos.x - m_ViewportBounds[0].x) / m_ViewportSize.x * 2.0f - 1.0f;
        float ny = 1.0f - (screenPos.y - m_ViewportBounds[0].y) / m_ViewportSize.y * 2.0f;
        glm::mat4 invVP = glm::inverse(m_EditorCamera.GetViewProjection());
        glm::vec4 nearP = invVP * glm::vec4(nx, ny, -1.0f, 1.0f);
        glm::vec4 farP = invVP * glm::vec4(nx, ny, 1.0f, 1.0f);
        if (std::abs(nearP.w) < 1e-8f || std::abs(farP.w) < 1e-8f)
            return {};
        glm::vec3 origin = glm::vec3(nearP) / nearP.w;
        glm::vec3 target = glm::vec3(farP) / farP.w;
        glm::vec3 dir = target - origin;
        if (glm::dot(dir, dir) < 1e-12f)
            return {};

        PickResult result;
        if (ScenePicking::Raycast(*m_Context, origin, glm::normalize(dir), result, m_ViewOptions.Gizmos))
            return result.Hit;
        return {};
    }

    bool ViewportPanel::PlacementPoint(const ImVec2& screenPos, glm::vec3& point, glm::vec3& normal)
    {
        if (m_ViewportSize.x <= 0.0f || m_ViewportSize.y <= 0.0f)
            return false;
        const glm::vec2 local(screenPos.x - m_ViewportBounds[0].x, screenPos.y - m_ViewportBounds[0].y);
        if (m_EditorCamera.Is2D() || !m_Context)
        {
            point = DropPointOnGround(local);
            normal = glm::vec3(0.0f, 0.0f, 1.0f);
            return true;
        }
        const float nx = local.x / m_ViewportSize.x * 2.0f - 1.0f;
        const float ny = 1.0f - local.y / m_ViewportSize.y * 2.0f;
        const glm::mat4 invVP = glm::inverse(m_EditorCamera.GetViewProjection());
        const glm::vec4 nearP = invVP * glm::vec4(nx, ny, -1.0f, 1.0f), farP = invVP * glm::vec4(nx, ny, 1.0f, 1.0f);
        if (std::abs(nearP.w) < 1e-8f || std::abs(farP.w) < 1e-8f)
            return false;
        const glm::vec3 origin = glm::vec3(nearP) / nearP.w;
        glm::vec3 dir = glm::vec3(farP) / farP.w - origin;
        if (glm::dot(dir, dir) < 1e-12f)
            return false;
        dir = glm::normalize(dir);
        // The visible surface (at triangle level on meshes, on the height field on terrain); the preview
        // itself does not count
        PickResult hit;
        if (ScenePicking::RaycastSurface(*m_Context, origin, dir, hit, m_PlaceIgnore))
        {
            point = hit.Point;
            normal = hit.Normal;
            return true;
        }
        // If there is no surface the ground plane (y = 0); if that is not in front either, 10 m
        // ahead of the camera
        normal = glm::vec3(0.0f, 1.0f, 0.0f);
        if (std::abs(dir.y) > 1e-6f)
        {
            const float t = -origin.y / dir.y;
            if (t > 0.0f && t < 10000.0f)
            {
                point = origin + dir * t;
                point.y = 0.0f;
                return true;
            }
        }
        point = origin + dir * 10.0f;
        return true;
    }

    void ViewportPanel::PlaceOnSurface(Entity e, const glm::vec3& point, const glm::vec3& normal)
    {
        if (!e || !e.HasComponent<TransformComponent>() || e.GetParent())
            return;
        auto& tc = e.GetComponent<TransformComponent>();
        if (m_EditorCamera.Is2D())
        {
            // 2D: only the position on the plane (z is kept: sprite 0, 2D camera 10)
            tc.Position.x = point.x;
            tc.Position.y = point.y;
            return;
        }
        // The lowest point of the bounding box in the direction of the surface normal touches the surface: a cube dropped on the
        // ground does not sink into it, an object dropped on a wall sits out of the wall (like Unreal Place Actors). An object
        // without bounds (light, sound, camera) is put at the point
        glm::vec3 offset(0.0f);
        glm::vec3 mn, mx;
        if (ScenePicking::GetLocalBounds(e, mn, mx))
        {
            const glm::mat3 rs = glm::mat3(tc.GetTransform());
            float lowest = std::numeric_limits<float>::max();
            for (int k = 0; k < 8; ++k)
            {
                const glm::vec3 c((k & 1) ? mx.x : mn.x, (k & 2) ? mx.y : mn.y, (k & 4) ? mx.z : mn.z);
                lowest = std::min(lowest, glm::dot(rs * c, normal));
            }
            offset = -normal * lowest;
        }
        tc.Position = point + offset;
    }

    namespace
    {
        // The world axis-aligned box of an entity's visual bounds (false: none, e.g. a light, a camera, a sound)
        bool WorldBounds(Entity e, glm::vec3& mn, glm::vec3& mx)
        {
            glm::vec3 lo, hi;
            if (!e || !e.HasComponent<TransformComponent>() || !ScenePicking::GetLocalBounds(e, lo, hi))
                return false;
            const glm::mat4& w = e.GetComponent<TransformComponent>().WorldTransform;
            mn = glm::vec3(std::numeric_limits<float>::max());
            mx = -mn;
            for (int k = 0; k < 8; ++k)
            {
                const glm::vec3 c((k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z);
                const glm::vec3 p = glm::vec3(w * glm::vec4(c, 1.0f));
                mn = glm::min(mn, p);
                mx = glm::max(mx, p);
            }
            return true;
        }

        void CollectTree(Entity e, std::vector<uint32_t>& out)
        {
            out.push_back((uint32_t)e);
            for (Entity c : e.GetChildren())
                CollectTree(c, out);
        }
    }

    bool ViewportPanel::CanSurfaceDrag() const
    {
        return m_Context && EditorState::Get().IsCollisionsEnabled() && EditorState::Get().IsEditing() && !m_EditorCamera.Is2D()
               && (m_GizmoType == ImGuizmo::TRANSLATE || m_GizmoType == -1);
    }

    void ViewportPanel::BeginSurfaceDrag(Entity grabbed)
    {
        if (!grabbed || !grabbed.HasComponent<TransformComponent>() || grabbed.GetParent())
            return;
        auto& state = EditorState::Get();
        bool selected = false;
        for (Entity e : state.GetSelectedEntities())
            selected = selected || e == grabbed;
        if (!selected)
        {
            // Like Roblox Studio: pressing on an object and dragging selects it and moves it
            if (m_SelectionCallback)
                m_SelectionCallback(grabbed, false);
            else
                state.SelectEntity(grabbed);
            m_SelectedEntity = state.GetSelectedEntity();
        }
        m_SurfaceDragGrabbed = (uint32_t)grabbed;
        m_SurfaceDragMoves.clear();
        m_PlaceIgnore.clear();   // the moved objects are not surfaces for themselves
        bool hasGrabbed = false;
        for (Entity e : state.GetSelectedEntities())
        {
            if (!e || !e.HasComponent<TransformComponent>())
                continue;
            CollectTree(e, m_PlaceIgnore);
            if (!e.GetParent())   // the top-level objects move; children follow their parents
            {
                const glm::vec3 p = e.GetComponent<TransformComponent>().Position;
                m_SurfaceDragMoves.push_back({ e, p, p });
                hasGrabbed = hasGrabbed || e == grabbed;
            }
        }
        if (!hasGrabbed)
        {
            m_SurfaceDragMoves.clear();
            m_PlaceIgnore.clear();
            return;
        }
        m_SurfaceDrag = true;
        ImGuizmo::Enable(false);   // the gizmo does not move the object at the same time
    }

    void ViewportPanel::UpdateSurfaceDrag()
    {
        if (!m_SurfaceDrag)
            return;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || !m_Context)
        {
            // Released: one undo step for the whole drag
            m_SurfaceDrag = false;
            ImGuizmo::Enable(true);
            m_PlaceIgnore.clear();
            bool moved = false;
            for (auto& m : m_SurfaceDragMoves)
                if (m.Target && m.Target.HasComponent<TransformComponent>())
                {
                    m.To = m.Target.GetComponent<TransformComponent>().Position;
                    moved = moved || m.To != m.From;
                }
            if (moved)
                UndoRedoManager::Get().Execute(std::make_shared<MoveEntitiesCommand>(m_SurfaceDragMoves));
            m_SurfaceDragMoves.clear();
            return;
        }
        if (!m_Context->m_Registry.valid((entt::entity)m_SurfaceDragGrabbed))
            return;
        Entity grabbed{ (entt::entity)m_SurfaceDragGrabbed, m_Context.get() };
        glm::vec3 point(0.0f), normal(0.0f, 1.0f, 0.0f);
        if (!grabbed.HasComponent<TransformComponent>() || !PlacementPoint(ImGui::GetMousePos(), point, normal))
            return;
        auto& tc = grabbed.GetComponent<TransformComponent>();
        const glm::vec3 before = tc.Position;
        PlaceOnSurface(grabbed, point, normal);
        // Snap: along the surface in snap steps (the object stays on the surface)
        auto& es = EditorState::Get();
        if (es.IsSnapEnabled() != ImGui::GetIO().KeyCtrl)
        {
            const float step = std::max(es.GetSnapValue(), 0.01f);
            const glm::vec3 an = glm::abs(normal);
            const int axis = (an.x > an.y && an.x > an.z) ? 0 : (an.y > an.z ? 1 : 2);
            for (int i = 0; i < 3; ++i)
                if (i != axis)
                    tc.Position[i] = std::round(tc.Position[i] / step) * step;
        }
        const glm::vec3 delta = tc.Position - before;
        for (auto& m : m_SurfaceDragMoves)
            if (m.Target && m.Target != grabbed && m.Target.HasComponent<TransformComponent>())
                m.Target.GetComponent<TransformComponent>().Position += delta;
    }

    float ViewportPanel::CollisionMoveFraction(const glm::vec3& delta)
    {
        if (!m_Context || glm::dot(delta, delta) < 1e-12f)
            return 1.0f;
        std::vector<uint32_t> moving;
        glm::vec3 amin(std::numeric_limits<float>::max()), amax(-std::numeric_limits<float>::max());
        bool any = false;
        for (Entity e : EditorState::Get().GetSelectedEntities())
        {
            if (!e)
                continue;
            const size_t from = moving.size();
            CollectTree(e, moving);
            for (size_t i = from; i < moving.size(); ++i)
            {
                glm::vec3 mn, mx;
                if (WorldBounds(Entity{ (entt::entity)moving[i], m_Context.get() }, mn, mx))
                {
                    amin = glm::min(amin, mn);
                    amax = glm::max(amax, mx);
                    any = true;
                }
            }
        }
        if (!any)
            return 1.0f;
        constexpr float eps = 1e-4f;
        float t = 1.0f;
        auto view = m_Context->m_Registry.view<TransformComponent>();
        for (auto h : view)
        {
            if (std::find(moving.begin(), moving.end(), (uint32_t)h) != moving.end() || !m_Context->IsEntityActive(h))
                continue;
            glm::vec3 bmin, bmax;
            if (!WorldBounds(Entity{ h, m_Context.get() }, bmin, bmax))
                continue;
            // Already inside each other when the move starts (put there before, or with Collide off; the user's image: a cube half sunk
            // into the floor): it may move out and along, but not deeper. The axis of the smallest overlap is the contact's direction;
            // moving toward the other object's centre on it is stopped
            bool overlap = true;
            for (int i = 0; i < 3; ++i)
                overlap = overlap && amax[i] > bmin[i] + eps && amin[i] < bmax[i] - eps;
            if (overlap)
            {
                int axis = 0;
                float least = std::numeric_limits<float>::max();
                for (int i = 0; i < 3; ++i)
                {
                    const float depth = std::min(amax[i] - bmin[i], bmax[i] - amin[i]);
                    if (depth < least)
                    {
                        least = depth;
                        axis = i;
                    }
                }
                const float out = (amin[axis] + amax[axis]) > (bmin[axis] + bmax[axis]) ? 1.0f : -1.0f;
                if (delta[axis] * out < -1e-9f)
                    t = 0.0f;
                continue;
            }
            // The swept boxes: the part of the move after which they overlap on all three axes (touching faces may slide along)
            float enter = -std::numeric_limits<float>::max(), leave = std::numeric_limits<float>::max();
            bool hits = true;
            for (int i = 0; i < 3 && hits; ++i)
            {
                if (std::abs(delta[i]) < 1e-9f)
                {
                    hits = amax[i] > bmin[i] + eps && amin[i] < bmax[i] - eps;
                    continue;
                }
                const float t0 = delta[i] > 0.0f ? (bmin[i] - amax[i]) / delta[i] : (bmax[i] - amin[i]) / delta[i];
                const float t1 = delta[i] > 0.0f ? (bmax[i] - amin[i]) / delta[i] : (bmin[i] - amax[i]) / delta[i];
                enter = std::max(enter, t0);
                leave = std::min(leave, t1);
            }
            if (hits && enter < leave && leave > 0.0f && enter < t)
                t = std::max(enter, 0.0f);
        }
        return t;
    }

    Entity ViewportPanel::PlaceCreateEntry(const std::string& id, const ImVec2& screenPos)
    {
        if (!m_Context || HierarchyPanel::GetCreatePlacement(id) == HierarchyPanel::CreatePlacement::None)
            return {};
        // The surface is found before the object is created (so the new object at its start
        // position does not get in the ray)
        glm::vec3 point(0.0f), normal(0.0f, 1.0f, 0.0f);
        const bool hasPoint = PlacementPoint(screenPos, point, normal);
        Entity e = HierarchyPanel::CreateFromEntry(m_Context.get(), id);
        if (e && hasPoint)
            PlaceOnSurface(e, point, normal);
        return e;
    }

    void ViewportPanel::UpdatePlacementDrag(const std::string& id, const ImVec2& screenPos, bool delivered)
    {
        if (!m_Context || !EditorState::Get().IsEditing())
            return;
        const auto placement = HierarchyPanel::GetCreatePlacement(id);
        if (placement == HierarchyPanel::CreatePlacement::None)
            return;
        m_PlaceSeenFrame = ImGui::GetFrameCount();
        // Grids with child objects (Tilemap, board): no preview, created on release
        if (placement == HierarchyPanel::CreatePlacement::OnDrop)
        {
            if (delivered)
                if (Entity e = PlaceCreateEntry(id, screenPos); e && m_SelectionCallback)
                    m_SelectionCallback(e, false);
            return;
        }
        if (!m_PlaceRoots.empty() && m_PlaceId != id)
            ClearPlacementPreview(true);
        if (m_PlaceRoots.empty())
        {
            // The preview object: all objects the entry creates count as the preview (they do not go into the undo record, they are
            // ignored in the ray test)
            std::unordered_set<uint32_t> before;
            for (auto h : m_Context->m_Registry.view<IDComponent>())
                before.insert((uint32_t)h);
            Entity root = HierarchyPanel::CreateFromEntry(m_Context.get(), id);
            if (!root)
                return;
            std::vector<uint64_t> uuids;
            m_PlaceRoots.push_back(root);
            for (auto h : m_Context->m_Registry.view<IDComponent>())
            {
                if (before.count((uint32_t)h))
                    continue;
                Entity e{ h, m_Context.get() };
                m_PlaceIgnore.push_back((uint32_t)h);
                uuids.push_back((uint64_t)e.GetComponent<IDComponent>().ID);
                if (e != root && !e.GetParent())
                    m_PlaceRoots.push_back(e);
            }
            EditorState::Get().SetPlacementPreview(uuids);
            m_PlaceId = id;
        }
        glm::vec3 point, normal;
        if (PlacementPoint(screenPos, point, normal))
            PlaceOnSurface(m_PlaceRoots.front(), point, normal);
        if (delivered)
        {
            // Placed: the undo record takes this as a "Create" step on the next frame
            Entity placed = m_PlaceRoots.front();
            EditorState::Get().ClearPlacementPreview();
            m_PlaceRoots.clear();
            m_PlaceIgnore.clear();
            m_PlaceId.clear();
            if (placed && m_SelectionCallback)
                m_SelectionCallback(placed, false);
        }
    }

    void ViewportPanel::ClearPlacementPreview(bool destroy)
    {
        if (destroy && m_Context)
            for (Entity e : m_PlaceRoots)
                if (e.IsValid())
                    m_Context->DestroyEntity(e);
        EditorState::Get().ClearPlacementPreview();
        m_PlaceRoots.clear();
        m_PlaceIgnore.clear();
        m_PlaceId.clear();
    }

    void ViewportPanel::HandlePicking()
    {
        ImGuiIO& io = ImGui::GetIO();
        const bool overGizmo = (m_GizmoType != -1 && m_GizmoType != kGizmoRect && EditorState::Get().HasSelection() && (ImGuizmo::IsOver() || ImGuizmo::IsUsing()))
                               || ImGuizmo::IsViewManipulateHovered() || ImGuizmo::IsUsingViewManipulate();

        if (m_ImageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.KeyAlt && !overGizmo && !m_SurfaceDrag)
        {
            m_PickPending = true;
            m_PickStart = io.MousePos;
            // Liste 6 item 5: pressing on an object can start dragging it over the surfaces (Collide on, Select / Move tool)
            m_SurfaceDragArmed = false;
            if (CanSurfaceDrag() && !io.KeyCtrl && !io.KeyShift)
            {
                Entity h = PickAt(io.MousePos);
                if (h && h.HasComponent<TransformComponent>() && !h.GetParent())
                {
                    m_SurfaceDragArmed = true;
                    m_SurfaceDragGrabbed = (uint32_t)h;
                }
            }
        }

        if (!m_PickPending)
            return;

        // If a drag happens (camera / gizmo) the selection is cancelled; a drag that began on an object moves it (Collide on)
        ImVec2 d(io.MousePos.x - m_PickStart.x, io.MousePos.y - m_PickStart.y);
        if (d.x * d.x + d.y * d.y > 16.0f || ImGuizmo::IsUsing())
        {
            m_PickPending = false;
            if (m_SurfaceDragArmed && !ImGuizmo::IsUsing() && ImGui::IsMouseDown(ImGuiMouseButton_Left) && m_Context
                && m_Context->m_Registry.valid((entt::entity)m_SurfaceDragGrabbed))
                BeginSurfaceDrag(Entity{ (entt::entity)m_SurfaceDragGrabbed, m_Context.get() });
            m_SurfaceDragArmed = false;
            return;
        }

        if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left))
            return;
        m_PickPending = false;

        Entity hit = PickAt(m_PickStart);
        const bool additive = io.KeyCtrl || io.KeyShift;
        if (!hit && additive)
            return; // Ctrl+click on empty space keeps the selection
        if (m_SelectionCallback)
            m_SelectionCallback(hit, additive);
        else if (hit)
            EditorState::Get().SelectEntity(hit);
        else
            EditorState::Get().ClearSelection();
        m_SelectedEntity = EditorState::Get().GetSelectedEntity();

        if (hit && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            FrameSelected();
    }

    glm::vec3 ViewportPanel::DropPointOnGround(const glm::vec2& local)
    {
        if (m_ViewportSize.x <= 0.0f || m_ViewportSize.y <= 0.0f)
            return m_EditorCamera.GetFocalPoint();
        float nx = local.x / m_ViewportSize.x * 2.0f - 1.0f;
        float ny = 1.0f - local.y / m_ViewportSize.y * 2.0f;
        glm::mat4 inv = glm::inverse(m_EditorCamera.GetViewProjection());
        glm::vec4 n0 = inv * glm::vec4(nx, ny, -1.0f, 1.0f), n1 = inv * glm::vec4(nx, ny, 1.0f, 1.0f);
        if (std::abs(n0.w) < 1e-8f || std::abs(n1.w) < 1e-8f)
            return m_EditorCamera.GetFocalPoint();
        glm::vec3 o = glm::vec3(n0) / n0.w;
        glm::vec3 d = glm::normalize(glm::vec3(n1) / n1.w - o);
        const bool is2D = m_EditorCamera.Is2D();
        const int axis = is2D ? 2 : 1;
        if (std::abs(d[axis]) > 1e-6f)
        {
            float t = -o[axis] / d[axis];
            if (t > 0.0f && t < 10000.0f)
            {
                glm::vec3 p = o + d * t;
                p[axis] = 0.0f;
                return p;
            }
        }
        return m_EditorCamera.GetFocalPoint();
    }

    void ViewportPanel::FrameSelected()
    {
        const auto& selected = EditorState::Get().GetSelectedEntities();
        if (selected.empty() || !m_Context)
            return;

        glm::vec3 mn(FLT_MAX), mx(-FLT_MAX);
        bool any = false;
        for (Entity e : selected)
        {
            if (!e || !e.HasComponent<TransformComponent>())
                continue;
            glm::vec3 bmin, bmax;
            if (!ScenePicking::GetWorldBounds(e, bmin, bmax))
            {
                glm::vec3 p = glm::vec3(e.GetComponent<TransformComponent>().WorldTransform[3]);
                bmin = p - glm::vec3(0.5f);
                bmax = p + glm::vec3(0.5f);
            }
            mn = glm::min(mn, bmin);
            mx = glm::max(mx, bmax);
            any = true;
        }
        if (!any)
            return;

        glm::vec3 center = (mn + mx) * 0.5f;
        float radius = std::max(0.25f, glm::length(mx - mn) * 0.5f);

        if (m_EditorCamera.Is2D())
        {
            float aspect = m_ViewportSize.y > 0.0f ? m_ViewportSize.x / m_ViewportSize.y : 1.0f;
            glm::vec3 ext = (mx - mn) * 0.5f;
            m_EditorCamera.SetOrthographicSize(std::max(0.5f, std::max(ext.y, ext.x / aspect) * 1.35f));
            m_EditorCamera.SetFocalPoint(glm::vec3(center.x, center.y, 0.0f));
        }
        else
        {
            float halfFov = glm::radians(m_EditorCamera.GetFOV()) * 0.5f;
            float distance = radius / std::sin(std::max(0.05f, halfFov)) * 1.6f;
            m_EditorCamera.SetFocalPoint(center);
            m_EditorCamera.SetDistance(std::max(distance, m_EditorCamera.GetNearClip() * 4.0f));
        }
        m_PostStack.ResetHistory();
    }

    void ViewportPanel::OnEvent(Event& e)
    {
        // Block the camera events if a gizmo is in use
        if (ImGuizmo::IsUsing() || ImGuizmo::IsUsingViewManipulate())
            return;
        m_EditorCamera.OnEvent(e);
    }
}
