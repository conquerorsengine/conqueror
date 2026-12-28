#include "Core/Profiling/FrameProfiler.h"
#include "GamePanel.h"
#include "StartupHold.h"
#include "ViewportPanel.h"
#include "Core/Math/Math.h"
#include "Renderer/RHI/RenderCommand.h"
#include "Renderer/PostProcess.h"
#include "Core/Input/Input.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Core/Time/TimeManager.h"
#include "Core/Recording/Recorder.h"
#include "Core/Project/Project.h"
#include "stb_image_write.h"
#include <glad/glad.h>
#include <ctime>
#include <filesystem>
#include "Core/Tiering/QualitySettings.h"
#include "Core/Logging/Log.h"
#include "Core/Debug/DebugDraw.h"
#include "Scene/Scene.h"
#include "EditorState.h"
#include "UndoRedo/UndoRedoManager.h"
#include "AISystem/Navigation/NavAgents.h"
#include "Scene/PostProcessVolume.h"
#include "Scene/Entity.h"
#include "Scene/Components.h"

#include "Core/Audio/AudioEngine.h"
#include "GameViewSettings.h"
#include "StatsPanel.h"
#include "UI/EditorUI.h"

#include "Scene/PixelPerfect.h"
#include "Renderer/GameViewModes.h"

#include <imgui.h>
#include <IconsFontAwesome6.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Conqueror::Editor
{
    GamePanel::GamePanel()
    {
        FramebufferSpecification fbSpec;
        fbSpec.Width = 1280;
        fbSpec.Height = 720;
        fbSpec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::RED_INTEGER, FramebufferTextureFormat::Depth };
        m_Framebuffer = Framebuffer::Create(fbSpec);
    }

    void GamePanel::OnUpdate(Timestep ts, bool isPlaying)
    {
        if (!m_TabVisible && !m_Playing && !(m_RecordSource && Recorder::IsRecording()))
            return;
        if (!isPlaying && HoldPausedImage())
        {
            CaptureDisplayedFrame(ts);   // a recording keeps getting the (held) image
            return;
        }
        RenderGameWarm(ts, isPlaying, false);
    }

    bool GamePanel::HoldPausedImage()
    {
        // 392: Pause stops the game, but the view kept being redrawn: the temporal anti-aliasing kept jittering, and with nothing moving
        // its 16-frame cycle showed on the edges (the paused character's outline and its shadow seemed to go on breathing, as if the idle
        // animation had not stopped). While paused the last image is held, as a paused game does not produce new frames. Any input in
        // the editor (a click, a key, the wheel, an edited field, an undo / redo) or a moved / added / deleted object redraws the view for
        // 30 frames, so edits made while paused show and the anti-aliasing settles; a size change redraws at once (OnImGuiRender). Step
        // draws a new frame
        const bool paused = m_Playing && EditorState::Get().IsPaused();
        if (!paused)
        {
            m_WasPaused = false;
            return false;
        }
        const ImGuiIO& io = ImGui::GetIO();
        bool input = ImGui::IsAnyItemActive() || io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f;
        for (int b = 0; b < ImGuiMouseButton_COUNT && !input; ++b)
            input = io.MouseDown[b];
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END && !input; ++k)
            input = ImGui::IsKeyDown((ImGuiKey)k);
        const uint64_t undoVersion = UndoRedoManager::Get().GetVersion();
        uint64_t signature = 1469598103934665603ull;
        if (m_Context)
        {
            auto view = m_Context->m_Registry.view<TransformComponent>();
            for (auto entity : view)
            {
                const auto& t = view.get<TransformComponent>(entity);
                const float v[9] = { t.Position.x, t.Position.y, t.Position.z, t.Rotation.x, t.Rotation.y, t.Rotation.z, t.Scale.x, t.Scale.y, t.Scale.z };
                const auto* bytes = reinterpret_cast<const unsigned char*>(v);
                for (size_t i = 0; i < sizeof(v); ++i)
                    signature = (signature ^ bytes[i]) * 1099511628211ull;
                signature = (signature ^ (uint64_t)(uint32_t)entity) * 1099511628211ull;
            }
        }
        if (!m_WasPaused)
        {
            // The click / shortcut that paused the game is not an edit: hold from the first paused frame
            m_WasPaused = true;
            m_PauseInputHeld = input;
            m_PauseLiveFrames = 0;
            m_PauseUndoVersion = undoVersion;
            m_PauseSceneSignature = signature;
            return true;
        }
        if (m_PauseInputHeld)
            m_PauseInputHeld = input;
        else if (input)
            m_PauseLiveFrames = 30;
        if (undoVersion != m_PauseUndoVersion || signature != m_PauseSceneSignature)
        {
            m_PauseUndoVersion = undoVersion;
            m_PauseSceneSignature = signature;
            m_PauseLiveFrames = 30;
        }
        if (m_PauseLiveFrames == 0)
            return true;
        --m_PauseLiveFrames;
        return false;
    }

    void GamePanel::RenderGameWarm(Timestep ts, bool isPlaying, bool renderOnly)
    {
        RenderGame(ts, isPlaying, renderOnly);
        bool cameraCut = false, sizeOnly = false;
        const uint32_t warmup = m_PostStack.TakeTemporalWarmup(&cameraCut, &sizeOnly);
        if (warmup && !(cameraCut && isPlaying))
        {
            // If the previous warm-up has not finished (a history that started in a hidden tab) it is not spread:
            // the first visible frame must come settled
            m_WarmupSpread = sizeOnly && m_PendingWarmup == 0;
            m_PendingWarmup = warmup;
        }
        else if (m_PendingWarmup > 0)
            --m_PendingWarmup;   // every frame drawn while hidden (or while the warm-up is spreading) added a sample to the history
        // Not warmed up while the tab is hidden (while playing it is drawn in the background; Play's first frame is drawn at the
        // old size before the tab comes to the front): when it becomes visible (mostly while redrawing at the new size in the same
        // frame) the remaining samples are filled
        if (!m_TabVisible || m_PendingWarmup == 0)
        {
            if (!renderOnly)
                CaptureDisplayedFrame(ts);
            return;
        }
        // 386: the warm-up is spread only if the size changed (Maximize On Play, the panel size; FSR 2, which cannot carry its history,
        // starts over): one extra draw per shown frame (the shown frame adds a sample too), 8 phases fill in 4 frames. They used to be drawn
        // all in the same frame: a 60-90 ms frame (a freeze) while maximising with FSR AA
        uint32_t count = m_WarmupSpread ? std::min(m_PendingWarmup, 1u) : m_PendingWarmup;
        m_PendingWarmup -= count;
        for (uint32_t i = 0; i < count; ++i)
        {
            CQ_PROFILE_SAMPLE("Game.TemporalWarmup", Rendering);
            RenderGame(Timestep(0.0f), isPlaying, true);
            // If the first redraw restarted the temporal method (the stale frame had been drawn with another method, it was dropped
            // from the history), the warm-up continues with the new method's cycle
            if (i == 0)
            {
                bool again = false;
                const uint32_t more = m_PostStack.TakeTemporalWarmup(nullptr, &again);
                if (more > 0)
                {
                    m_WarmupSpread = again;
                    if (again)
                        m_PendingWarmup = std::max(m_PendingWarmup, more);
                    else
                        count = std::max(count, 1u + more);
                }
            }
        }
        if (!renderOnly)
            CaptureDisplayedFrame(ts);
    }

    void GamePanel::CaptureDisplayedFrame(Timestep ts)
    {
        // Recording and screenshots (the final, post-processed image). When the temporal history restarts (an AA change, Play) the
        // frame is redrawn in the warm-up cycle; the first draw is not shown. The recording and screenshots used to take that first
        // draw: on every AA change the recording had a blurry frame never seen on screen
        if (m_Framebuffer && m_ViewportSize.x > 0 && m_ViewportSize.y > 0)
        {
            const uint32_t width = static_cast<uint32_t>(m_ViewportSize.x);
            const uint32_t height = static_cast<uint32_t>(m_ViewportSize.y);
            uint32_t colorTex = m_Framebuffer->GetColorAttachmentRendererID(0);
            if (m_RecordSource)
                Recorder::SubmitFrame(colorTex, width, height, ts.GetSeconds());
            if (m_ScreenshotRequested)
            {
                m_ScreenshotRequested = false;
                std::vector<uint8_t> pixels((size_t)width * height * 4);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glGetTextureImage(colorTex, 0, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)pixels.size(), pixels.data());
                for (size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
                auto project = Project::GetActiveProjectDirectory();
                std::filesystem::path dir = (project.empty() ? std::filesystem::current_path() : project) / "Screenshots";
                std::error_code ec;
                std::filesystem::create_directories(dir, ec);
                std::time_t t = std::time(nullptr);
                char name[64];
                std::strftime(name, sizeof(name), "Screenshot_%Y%m%d_%H%M%S.png", std::localtime(&t));
                std::string path = (dir / name).string();
                stbi_flip_vertically_on_write(1);
                bool ok = stbi_write_png(path.c_str(), (int)width, (int)height, 4, pixels.data(), (int)width * 4) != 0;
                stbi_flip_vertically_on_write(0);
                if (ok) CQ_CORE_INFO("Screenshot saved: {0}", path);
                else CQ_CORE_ERROR("Screenshot failed: {0}", path);
            }
        }
    }

    void GamePanel::RenderGame(Timestep ts, bool isPlaying, bool renderOnly)
    {
        CQ_PROFILE_SAMPLE("Game.Render", Rendering);
        if (m_Framebuffer && m_ViewportSize.x > 0 && m_ViewportSize.y > 0)
        {
            uint32_t width = static_cast<uint32_t>(m_ViewportSize.x);
            uint32_t height = static_cast<uint32_t>(m_ViewportSize.y);
            PixelPerfect::View pixelView;

            if (m_Context)
            {
                m_Context->SetViewportBounds(m_ViewportBounds[0], m_ViewportBounds[1]);
                m_Context->SetViewportHovered(m_ViewportHovered);
                m_Context->SetUseEditorCameraForScripts(false);

                auto cameraEntity = m_Context->GetPrimaryCameraEntity();
                if (!cameraEntity)
                {
                    auto view = m_Context->m_Registry.view<CameraComponent>();
                    if (!view.empty())
                        cameraEntity = Entity{ *view.begin(), m_Context.get() };
                }

                m_HasCamera = cameraEntity && cameraEntity.HasComponent<CameraComponent>();
                // A scene made only of screen-space UI (a main menu) counts as "something drawing" too: so the warning text does not
                // overlap the UI
                m_HasOverlayUI = !m_Context->m_Registry.view<CanvasComponent>().empty();
                if (cameraEntity && cameraEntity.HasComponent<CameraComponent>())
                {
                    auto& cc = cameraEntity.GetComponent<CameraComponent>();
                    if (!cc.FixedAspectRatio)
                        cc.Camera.SetViewportSize(width, height);

                    auto& tc = cameraEntity.GetComponent<TransformComponent>();
                    glm::mat4 viewMatrix = glm::inverse(tc.WorldTransform);
                    glm::mat4 projMatrix = cc.Camera.GetProjection();
                    m_Context->SetEditorViewProjection(projMatrix * viewMatrix);
                }
                // Pixel Perfect Camera: the scene may be drawn at a low resolution and upscaled by an
                // integer factor
                pixelView = PixelPerfect::Resolve(*m_Context, width, height);
            }
            const uint32_t sceneWidth = pixelView.Active ? pixelView.RenderWidth : width;
            const uint32_t sceneHeight = pixelView.Active ? pixelView.RenderHeight : height;

            {
                CQ_PROFILE_SAMPLE("Game.BeginScene", Rendering);
                m_PostStack.BeginScene(sceneWidth, sceneHeight);
            }
            // The background colour from the camera's Background setting (Unity: orthographic
            // camera = solid blue)
            glm::vec3 bgSrgb = m_Context ? m_Context->ResolveCameraBackground(m_Context->GetPrimaryCameraEntity()).Color : glm::vec3(0.1f);
            glm::vec3 bg = m_PostStack.SceneClearColor(Math::SRGBToLinear(bgSrgb));
            RenderCommand::SetClearColor({ bg.r, bg.g, bg.b, 1.0f });
            RenderCommand::Clear();
            RenderCamera postCamera;

            // Like Unreal, while playing F1 wireframe / F2 unlit / F3 lit / F4 lighting only (266); the normal view when the
            // game stops
            if (!isPlaying)
                GameViewModes::Set(GameViewModes::Mode::Lit);
            else if (!renderOnly && (m_ViewportFocused || Input::GetAppliedCursorMode() != 0))
                GameViewModes::HandleHotkeys();
            // The F1-F4 view mode changes at once (275): in a debug view the temporal histories freeze on the last lit
            // frame
            m_PostStack.SetHoldTemporalHistory(GameViewModes::Current() != GameViewModes::Mode::Lit);
            GameViewModes::BeginScene();
            if (m_Context && isPlaying && !renderOnly)
            {
                m_Context->OnUpdateRuntime(ts, false);
            }
            else if (m_Context)
            {
                m_Context->OnUpdateRuntime(ts, true);
            }

            if (m_Context)
            {
                Entity cameraEntity = m_Context->GetPrimaryCameraEntity();
                if (!cameraEntity)
                {
                    auto view = m_Context->m_Registry.view<CameraComponent>();
                    if (!view.empty())
                        cameraEntity = Entity{ *view.begin(), m_Context.get() };
                }

                if (cameraEntity && cameraEntity.HasComponent<CameraComponent>())
                {
                    auto& tc = cameraEntity.GetComponent<TransformComponent>();
                    auto& cc = cameraEntity.GetComponent<CameraComponent>();
                    glm::mat4 viewMatrix = glm::inverse(tc.WorldTransform);
                    glm::mat4 vp = cc.Camera.GetProjection() * viewMatrix;
                    postCamera = RenderCamera::FromSceneCamera(cc.Camera, tc.WorldTransform, sceneWidth, sceneHeight);
                    DebugDraw::SetCameraPosition(glm::vec3(tc.WorldTransform[3]));
                    if (!renderOnly)
                        DebugDraw::Update(ts);
                    // The Debug menu (Godot): colliders, the navigation mesh and agent paths in the game. 356: the lines are drawn after
                    // post-processing (below; as in the Viewport, like Unreal's debug primitives / Unity Gizmos). They used to go into the
                    // temporal anti-aliasing with the scene: when turned on they appeared over 15 frames, when turned off they stayed in the
                    // history and faded for seconds on the edge against the sky (25 frames after Visible Collision Shapes was turned off the
                    // cube's edge was still 12 levels lighter)
                    m_Context->DrawRuntimeDebug();
                    DebugDraw::Defer(vp);
                    // 356: the navigation view after post-processing too (below)
                    if (Scene::RuntimeDebug().Navigation)
                        NavAgents::DeferDebug(m_Context->GetNavMesh(), vp);
                }
            }

            {
                CQ_PROFILE_SAMPLE("Game.EndScene", Rendering);
                GameViewModes::EndScene();
                m_PostStack.EndScene();
            }

            m_Framebuffer->Bind();
            RenderCommand::SetViewport(0, 0, width, height);
            // Black outside the Pixel Perfect frame (letterbox / pillarbox)
            RenderCommand::SetClearColor(pixelView.Active ? glm::vec4(0.0f, 0.0f, 0.0f, 1.0f) : glm::vec4(0.1f, 0.1f, 0.1f, 1.0f));
            RenderCommand::Clear();
            m_Framebuffer->ClearAttachment(1, -1);
            if (pixelView.Active)
                RenderCommand::SetViewport(pixelView.Output.x, pixelView.Output.y, pixelView.Output.z, pixelView.Output.w);
            m_PostStack.SetPointUpscale(pixelView.PointSample);

            // The Post Process Volumes are blended by the game camera's position
            PostProcessSettings post = m_Context ? PostProcessVolumes::Resolve(*m_Context, m_Context->GetRenderSettings().Post, postCamera.Position) : PostProcessSettings{};
            if (!GameViewModes::PostEffectsAllowed())
                post.Enabled = false;
            // The visible sky is always tone-mapped (so it does not blow out to white in an empty
            // scene)
            const bool skyVisible = m_Context && m_Context->GetRenderSettings().Environment.Sky != SkyMode::SolidColor
                                 && m_Context->ResolveCameraBackground(m_Context->GetPrimaryCameraEntity()).DrawSky;
            m_PostStack.Render(post, postCamera, TimeManager::GetTime(), !m_Context || m_Context->HasRenderable3D() || skyVisible);
            // 356: the deferred debug lines (colliders, Debug.DrawLine) over the final image; the scene depth is copied into this
            // buffer, a line behind objects is hidden
            if (DebugDraw::HasDeferred() && !DebugDraw::HasContent())
                DebugDraw::DropDeferred();
            if (DebugDraw::HasDeferred() || NavAgents::HasDeferredDebug())
            {
                const auto& fbSpec = m_Framebuffer->GetSpecification();
                m_PostStack.CopySceneDepthTo(m_Framebuffer->GetRendererID(), std::min(width, fbSpec.Width), std::min(height, fbSpec.Height));
                m_Framebuffer->Bind();
                if (pixelView.Active)
                    RenderCommand::SetViewport(pixelView.Output.x, pixelView.Output.y, pixelView.Output.z, pixelView.Output.w);
                else
                    RenderCommand::SetViewport(0, 0, width, height);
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
                // 365: the collider / debug lines are compared with the scene depth with a slope margin
                DebugDraw::SetDeferredSceneDepth(m_PostStack.GetSceneDepthTexture(),
                                                 pixelView.Active ? glm::vec4(pixelView.Output) : glm::vec4(0.0f, 0.0f, (float)width, (float)height),
                                                 postCamera.Projection);
                DebugDraw::RenderDeferred(renderOnly);
                glDepthFunc((GLenum)depthFunc);
                glBlendFuncSeparate((GLenum)blendSrc, (GLenum)blendDst, (GLenum)blendSrcA, (GLenum)blendDstA);
                if (depthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
                if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
            }
            RenderCommand::SetViewport(0, 0, width, height);

            // UI (screen-space canvases): after post-processing, at the game resolution
            if (m_Context)
            {
                m_Context->SetUIScreenSize({ (float)width, (float)height });
                // The UI is not updated on a redraw (the events once per frame; RenderScreenSpace sets up the layout for the
                // new size)
                if (!renderOnly)
                {
                    CQ_PROFILE_SAMPLE("UI.Update", UI);
                    UIInputState input = isPlaying ? m_UIInput : UIInputState{};
                    UISystem::Update(*m_Context, { (float)width, (float)height }, input, ts.GetSeconds());
                    m_UIInput.MousePressed = m_UIInput.MouseReleased = false;
                    m_UIInput.Scroll = 0.0f;
                    m_UIInput.Characters.clear();
                    m_UIInput.Backspace = m_UIInput.Delete = m_UIInput.Enter = m_UIInput.Escape = m_UIInput.Tab = false;
                    m_UIInput.Left = m_UIInput.Right = m_UIInput.Home = m_UIInput.End = false;
                    m_UIInput.Up = m_UIInput.Down = m_UIInput.Space = false;
                }
                CQ_PROFILE_SAMPLE("UI.RenderScreenSpace", UI);
                UISystem::RenderScreenSpace(*m_Context, { (float)width, (float)height });
            }

            m_Framebuffer->Unbind();
        }
    }

    bool GamePanel::IsMaximized() const
    {
        return m_Playing && GameViewSettings::Get().MaximizeOnPlay;
    }

    void GamePanel::DrawToolbar()
    {
        auto& gv = GameViewSettings::Get();
        const float barH = 30.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        dl->AddRectFilled(start, ImVec2(start.x + width, start.y + barH), ImGui::GetColorU32(ImGuiCol_MenuBarBg));
        dl->AddLine(ImVec2(start.x, start.y + barH - 1.0f), ImVec2(start.x + width, start.y + barH - 1.0f), ImGui::GetColorU32(ImGuiCol_Border));

        ImGui::SetCursorScreenPos(ImVec2(start.x + 6.0f, start.y + 3.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 5.0f));

        auto toggle = [](const char* label, bool& value, const char* tooltip)
        {
            if (value)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, UI::Colors::AccentDim);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::Colors::Accent);
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
            }
            bool pressed = ImGui::Button(label);
            ImGui::PopStyleColor(2);
            if (pressed)
                value = !value;
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("%s", tooltip);
            return pressed;
        };

        // Left: scale
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Scale");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(110.0f);
        ImGui::SliderFloat("##GameScale", &gv.Scale, 0.25f, 4.0f, "%.2fx", ImGuiSliderFlags_Logarithmic);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
            gv.Scale = 1.0f;
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("Zoom the game view (right click: fit)");

        // Middle: the resolution picker
        {
            const char* current = gv.Current().Name.c_str();
            const float comboW = std::clamp(ImGui::CalcTextSize(current).x + 60.0f, 160.0f, 240.0f);
            const float centerX = start.x + (width - comboW) * 0.5f;
            ImGui::SameLine();
            if (ImGui::GetCursorScreenPos().x < centerX)
                ImGui::SetCursorScreenPos(ImVec2(centerX, ImGui::GetCursorScreenPos().y));
            ImGui::SetNextItemWidth(comboW);
            if (ImGui::BeginCombo("##GameResolution", (std::string(ICON_FA_DISPLAY "  ") + current).c_str()))
            {
                for (int i = 0; i < (int)gv.Presets.size(); ++i)
                {
                    if (i == 5) ImGui::Separator();
                    if (ImGui::Selectable(gv.Presets[(size_t)i].Name.c_str(), gv.Selected == i))
                        gv.Selected = i;
                }
                ImGui::Separator();
                ImGui::TextDisabled("Custom");
                static int custom[2] = { 1600, 900 };
                ImGui::SetNextItemWidth(140.0f);
                ImGui::InputInt2("##CustomRes", custom);
                ImGui::SameLine();
                if (ImGui::Button("Add"))
                {
                    custom[0] = std::clamp(custom[0], 16, 8192);
                    custom[1] = std::clamp(custom[1], 16, 8192);
                    char name[64];
                    snprintf(name, sizeof(name), "%dx%d (Custom)", custom[0], custom[1]);
                    gv.Presets.push_back({ name, custom[0], custom[1], 0.0f });
                    gv.Selected = (int)gv.Presets.size() - 1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("Game view resolution / aspect ratio");
        }

        // Right: maximise on play, sound, statistics
        {
            const float rightW = ImGui::CalcTextSize(ICON_FA_MAXIMIZE " Maximize On Play").x + ImGui::CalcTextSize(ICON_FA_VOLUME_XMARK).x
                               + ImGui::CalcTextSize(ICON_FA_CHART_SIMPLE " Stats").x + 6.0f * 8.0f + 20.0f;
            ImGui::SameLine();
            float x = start.x + width - rightW;
            if (ImGui::GetCursorScreenPos().x < x)
                ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y));
            toggle(ICON_FA_MAXIMIZE " Maximize On Play", gv.MaximizeOnPlay, "Maximize the Game view while playing");
            ImGui::SameLine();
            toggle(gv.MuteAudio ? ICON_FA_VOLUME_XMARK : ICON_FA_VOLUME_HIGH, gv.MuteAudio, "Mute game audio");
            ImGui::SameLine();
            toggle(ICON_FA_CHART_SIMPLE " Stats##GameStatsToggle", gv.ShowStats, "Show rendering statistics");
        }

        ImGui::PopStyleVar(3);
        ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + barH));

        // Apply the mute state to the audio engine (only when it changes)
        if (gv.MuteAudio != m_WasMuted)
        {
            auto& audio = AudioEngine::Get();
            if (gv.MuteAudio)
            {
                m_SavedVolume = audio.GetMasterVolume();
                audio.SetMasterVolume(0.0f);
            }
            else
            {
                audio.SetMasterVolume(m_SavedVolume > 0.0f ? m_SavedVolume : 1.0f);
            }
            m_WasMuted = gv.MuteAudio;
        }
    }

    void GamePanel::OnImGuiRender()
    {
        auto& gv = GameViewSettings::Get();
        const bool maximized = IsMaximized();

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ 0, 0 });
        bool visible;
        if (maximized)
        {
            // 380: submitted (empty) even while the docked "Game" window is maximised: the tab of a window that is not submitted
            // counted as closed, and the dock node brought the Viewport tab to the front; when the maximise closed, the Viewport
            // showed for a moment and then it went back to the Game
            ImGui::Begin("Game", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs);
            ImGui::End();
            // Cover the whole editor area while playing
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->WorkPos);
            ImGui::SetNextWindowSize(vp->WorkSize);
            ImGui::SetNextWindowViewport(vp->ID);
            ImGui::SetNextWindowFocus();
            // NoNavInputs: so the game keys (arrow keys, Space ...) do not navigate / change the toolbar widgets
            visible = ImGui::Begin("Game (Maximized)", nullptr,
                                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoNavInputs);
        }
        else
        {
            SkipPanelBackground("Game");
            visible = ImGui::Begin("Game", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs);
        }
        ImGui::PopStyleVar();
        // While the editor's dock layout is not built (start-up) the Game view is not drawn: its tab is behind the Scene view in the finished layout
        if (StartupHold::Active())
            visible = false;
        m_TabVisible = visible;
        if (m_FocusRequested)
        {
            m_FocusRequested = false;
            ImGui::SetWindowFocus();
        }

        if (!visible)
        {
            m_ViewportFocused = false;
            m_ViewportHovered = false;
            ImGui::End();
            return;
        }

        m_ViewportFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        DrawToolbar();

        // Panel area (below the toolbar)
        ImVec2 areaPos = ImGui::GetCursorScreenPos();
        ImVec2 area = ImGui::GetContentRegionAvail();
        area.x = std::floor(area.x);
        area.y = std::floor(area.y);
        if (area.x < 1.0f || area.y < 1.0f)
        {
            ImGui::End();
            return;
        }
        ImGui::GetWindowDrawList()->AddRectFilled(areaPos, ImVec2(areaPos.x + area.x, areaPos.y + area.y), IM_COL32(12, 12, 14, 255));
        gv.LastGamePanelSize = { area.x, area.y };

        // The render resolution (a fixed resolution or a ratio) and the display size on screen
        glm::ivec2 renderSize = gv.RenderSize({ area.x, area.y });
        renderSize = glm::clamp(renderSize, glm::ivec2(1), glm::ivec2(8192));
        float fit = std::min(area.x / (float)renderSize.x, area.y / (float)renderSize.y);
        float displayScale = fit * gv.Scale;
        ImVec2 displaySize(std::floor(renderSize.x * displayScale), std::floor(renderSize.y * displayScale));
        ImVec2 imagePos(std::floor(areaPos.x + (area.x - displaySize.x) * 0.5f), std::floor(areaPos.y + (area.y - displaySize.y) * 0.5f));

        glm::vec2 newViewportSize = { (float)renderSize.x, (float)renderSize.y };
        // If the size changed (at Play start / when maximised / when the tab becomes visible / while resizing by hand) the game is redrawn at
        // once at the new size in this ImGui frame: the shown image is always the size of the area (it used to be stretched for a frame or
        // dark until it settled: 196, 238)
        if (newViewportSize != m_ViewportSize)
        {
            m_Framebuffer->Resize((uint32_t)renderSize.x, (uint32_t)renderSize.y);
            m_ViewportSize = newViewportSize;
            RenderGameWarm(Timestep(0.0f), m_Playing, true);
        }
        else if (m_PendingWarmup > 0)
        {
            // 345: the tab came to the front this frame (Play: the game's first frame was drawn before the Game tab came to the front,
            // not warmed up). The remaining jitter samples are filled in this frame before the image is shown. They used to be filled on
            // the next frame: the un-warmed first frame stayed on screen for the duration of the warm-up (~0.1 s), and the image looked
            // different for a moment as the game started
            RenderGameWarm(Timestep(0.0f), m_Playing, true);
        }

        // Image (crop if it overflows the area)
        ImGui::PushClipRect(areaPos, ImVec2(areaPos.x + area.x, areaPos.y + area.y), true);
        ImGui::SetCursorScreenPos(imagePos);
        uint64_t textureID = m_Framebuffer->GetColorAttachmentRendererID(0);
        PanelImage((ImTextureID)textureID, m_ViewportSize, displaySize);
        m_ViewportHovered = ImGui::IsItemHovered();
        // When the view mode changes, "View Mode: Wireframe (F1)" at the top left for 2 seconds
        if (const std::string banner = GameViewModes::Banner(); !banner.empty() && m_Playing)
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 ts = ImGui::CalcTextSize(banner.c_str());
            const ImVec2 at(imagePos.x + 10.0f, imagePos.y + 10.0f);
            dl->AddRectFilled(ImVec2(at.x - 6.0f, at.y - 4.0f), ImVec2(at.x + ts.x + 6.0f, at.y + ts.y + 4.0f), IM_COL32(0, 0, 0, 160), 4.0f);
            dl->AddText(at, IM_COL32(235, 236, 240, 255), banner.c_str());
        }
        // Unity: "No cameras rendering"
        if (!m_HasCamera && !m_HasOverlayUI)
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const char* line1 = "No cameras rendering";
            const char* line2 = "Add one with GameObject > Camera, or set a camera as Primary.";
            ImVec2 s1 = ImGui::CalcTextSize(line1), s2 = ImGui::CalcTextSize(line2);
            ImVec2 c(imagePos.x + displaySize.x * 0.5f, imagePos.y + displaySize.y * 0.5f);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.4f, ImVec2(c.x - s1.x * 0.7f, c.y - s1.y * 1.6f), IM_COL32(220, 222, 228, 230), line1);
            dl->AddText(ImVec2(c.x - s2.x * 0.5f, c.y + 4.0f), IM_COL32(150, 154, 162, 220), line2);
        }
        ImGui::PopClipRect();

        // UI input (mapped to image pixels, bottom-left origin). Press / release accumulate until the next update.
        {
            ImGuiIO& io = ImGui::GetIO();
            glm::vec2 rel((io.MousePos.x - imagePos.x) / std::max(displaySize.x, 1.0f), (io.MousePos.y - imagePos.y) / std::max(displaySize.y, 1.0f));
            m_UIInput.Valid = m_ViewportHovered || ImGui::IsMouseDown(ImGuiMouseButton_Left);
            m_UIInput.MousePosition = glm::vec2(rel.x * renderSize.x, (1.0f - rel.y) * renderSize.y);
            m_UIInput.MouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
            if (m_ViewportHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) m_UIInput.MousePressed = true;
            if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) m_UIInput.MouseReleased = true;
            if (m_ViewportHovered) m_UIInput.Scroll += io.MouseWheel;
            if (m_ViewportFocused)
            {
                for (int i = 0; i < io.InputQueueCharacters.Size; ++i)
                    m_UIInput.Characters.push_back((uint32_t)io.InputQueueCharacters[i]);
                m_UIInput.Backspace |= ImGui::IsKeyPressed(ImGuiKey_Backspace);
                m_UIInput.Delete |= ImGui::IsKeyPressed(ImGuiKey_Delete);
                m_UIInput.Enter |= ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
                m_UIInput.Escape |= ImGui::IsKeyPressed(ImGuiKey_Escape);
                m_UIInput.Left |= ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
                m_UIInput.Right |= ImGui::IsKeyPressed(ImGuiKey_RightArrow);
                m_UIInput.Home |= ImGui::IsKeyPressed(ImGuiKey_Home);
                m_UIInput.End |= ImGui::IsKeyPressed(ImGuiKey_End);
                m_UIInput.Up |= ImGui::IsKeyPressed(ImGuiKey_UpArrow);
                m_UIInput.Down |= ImGui::IsKeyPressed(ImGuiKey_DownArrow);
                m_UIInput.Space |= ImGui::IsKeyPressed(ImGuiKey_Space, false);
            }
        }

        // The image bounds for game input (screen coordinates)
        m_ViewportBounds[0] = { imagePos.x, imagePos.y };
        m_ViewportBounds[1] = { imagePos.x + displaySize.x, imagePos.y + displaySize.y };

        // Resolution info (small text under the image area)
        if (gv.Current().Width > 0 || gv.Scale != 1.0f)
        {
            char info[64];
            snprintf(info, sizeof(info), "%d x %d  (%.0f%%)", renderSize.x, renderSize.y, displayScale * 100.0f);
            ImVec2 ts = ImGui::CalcTextSize(info);
            ImVec2 p(areaPos.x + area.x - ts.x - 8.0f, areaPos.y + area.y - ts.y - 6.0f);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + ts.x + 4, p.y + ts.y + 2), IM_COL32(0, 0, 0, 150), 4.0f);
            ImGui::GetWindowDrawList()->AddText(p, IM_COL32(220, 220, 220, 230), info);
        }

        if (gv.ShowStats && m_StatsPanel)
        {
            if (m_Context)
                m_StatsPanel->SetEntityCount((uint32_t)m_Context->m_Registry.view<IDComponent>().size());
            m_StatsPanel->DrawOverlay("##GameStats", ImVec2(areaPos.x + area.x - 8.0f, areaPos.y + 8.0f), true, m_StatsExpanded, area.y - 16.0f);
        }

        ImGui::End();
    }

    void GamePanel::OnEvent(Event&)
    {
    }
}
