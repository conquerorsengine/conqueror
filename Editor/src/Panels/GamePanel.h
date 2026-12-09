#pragma once

#include "Core/Events/Event.h"
#include "Core/Time/Timestep.h"
#include "Renderer/RHI/Framebuffer.h"
#include "Renderer/PostProcess.h"
#include "UI/UISystem.h"

#include <glm/glm.hpp>
#include <memory>
#include <algorithm>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::Editor
{
    class StatsPanel;

    // Game panel - the game's runtime view (no editor tools)
    class GamePanel
    {
    public:
        GamePanel();
        ~GamePanel() = default;

        void SetContext(const std::shared_ptr<Scene>& scene) { m_Context = scene; }

        void OnUpdate(Timestep ts, bool isPlaying);
        void OnImGuiRender();
        void OnEvent(Event& e);

        glm::vec2 GetViewportSize() const { return m_ViewportSize; }
        void RequestScreenshot() { m_ScreenshotRequested = true; }
        std::shared_ptr<Framebuffer> GetFramebuffer() const { return m_Framebuffer; }
        PostProcessStack& GetPostProcessStack() { return m_PostStack; }   // automation: the motion vector texture (game_velocity_marks)
        const glm::vec2* GetImageBounds() const { return m_ViewportBounds; }   // the corners of the image on screen (ImGui coordinates)
        bool HasCamera() const { return m_HasCamera; }
        void SetStatsPanel(StatsPanel* stats) { m_StatsPanel = stats; }
        // For "Maximize On Play" during play
        void SetPlaying(bool playing) { m_Playing = playing; }
        // The window is closed (OnImGuiRender is not called): not drawn in edit mode
        void MarkHidden() { m_TabVisible = false; }
        // 364: is the recording from this view (started with Record Game in front or while playing); drawn while hidden
        // too, the recording does not freeze
        void SetRecordSource(bool on) { m_RecordSource = on; }
        bool IsTabVisible() const { return m_TabVisible; }
        bool IsMaximized() const;
        bool IsViewportFocused() const { return m_ViewportFocused; }
        // The mouse was locked back to the game (276): the Game window takes focus; a right / middle click does not give focus in
        // ImGui, F1-F4 and the game keys would die
        void RequestFocus() { m_FocusRequested = true; }
        bool IsViewportHovered() const { return m_ViewportHovered; }
        // The middle of the game image (ImGui screen coordinates)
        glm::vec2 GetViewportCenter() const { return (m_ViewportBounds[0] + m_ViewportBounds[1]) * 0.5f; }
        // 244: the resolution the game is drawn at and the size of the image shown on screen (aspect ratio
        // check)
        glm::vec2 GetRenderSize() const { return m_ViewportSize; }
        glm::vec2 GetDisplaySize() const { return m_ViewportBounds[1] - m_ViewportBounds[0]; }
        // Game render pixel (bottom-left origin) -> ImGui screen coordinates
        glm::vec2 RenderToScreen(const glm::vec2& renderPx) const
        {
            glm::vec2 size = m_ViewportBounds[1] - m_ViewportBounds[0];
            return { m_ViewportBounds[0].x + renderPx.x / std::max(m_ViewportSize.x, 1.0f) * size.x,
                     m_ViewportBounds[1].y - renderPx.y / std::max(m_ViewportSize.y, 1.0f) * size.y };
        }

    private:
        std::shared_ptr<Scene> m_Context;
        std::shared_ptr<Framebuffer> m_Framebuffer;
        glm::vec2 m_ViewportSize = { 0.0f, 0.0f };
        glm::vec2 m_ViewportBounds[2]{};

        bool m_ViewportFocused = false;
        bool m_ViewportHovered = false;
        bool m_HasCamera = true;   // otherwise a "no camera" warning in the view
        bool m_HasOverlayUI = false;

        PostProcessStack m_PostStack;
        bool m_FocusRequested = false;
        bool m_ScreenshotRequested = false;

        void DrawToolbar();
        void RenderGame(Timestep ts, bool isPlaying, bool renderOnly);
        // RenderGame + if the temporal history restarted, the same scene state is redrawn for the rest of the jitter cycle (339 / 328: so
        // the gaps between the cubes do not flicker in the first frames on Play / Stop / returning to the tab; not done on a camera cut in
        // the game, so it does not hitch)
        void RenderGameWarm(Timestep ts, bool isPlaying, bool renderOnly);
        // The frame going to the recording (Record) and to screenshots: the last image shown in the Game view, after the warm-up
        // redraws
        void CaptureDisplayedFrame(Timestep ts);

        StatsPanel* m_StatsPanel = nullptr;
        bool m_StatsExpanded = true;
        bool m_Playing = false;
        // Was the tab visible in the last ImGui frame: a hidden Game tab is not drawn in edit mode (as in Unity; in
        // the same tab group as the scene view the editor's GPU load doubled). The update continues in the game.
        bool m_TabVisible = true;
        bool m_RecordSource = true;
        uint32_t m_PendingWarmup = 0;   // RenderGameWarm: the samples of a history that restarted while hidden, to be filled when it becomes visible
        bool m_WarmupSpread = false;   // 386: the warm-up is spread over the next frames (only the size changed)
        bool m_WasMuted = false;
        float m_SavedVolume = 1.0f;
        UIInputState m_UIInput;          // Gathered in the ImGui frame, consumed in the next OnUpdate
        // 392: while the game is paused the image holds still (see OnUpdate)
        bool HoldPausedImage();
        bool m_WasPaused = false;
        bool m_PauseInputHeld = false;   // the input that paused the game (click / shortcut) is still held
        uint32_t m_PauseLiveFrames = 0;
        uint64_t m_PauseUndoVersion = 0;
        uint64_t m_PauseSceneSignature = 0;   // entity count + local transforms (changes made without input: automation, MCP tools)
    };
}
