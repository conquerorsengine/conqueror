#pragma once

#include "Core/Debug/RendererStats.h"

#include <imgui.h>
#include <array>

namespace Conqueror::Editor
{
    // Statistics: drawn as an overlay pinned to the top right corner of the Scene / Game views,
    // collapsible with ">" (not a separate floating window).
    class StatsPanel
    {
    public:
        bool IsShowingFPS() const { return (m_Ready && m_ShownFPS > 0.0f) || m_ProvisionalMs > 0.0f; }
        float GetShownFPS() const { return m_ShownFPS; }
        StatsPanel() = default;
        ~StatsPanel() = default;

        // Backward compatibility: a separate window
        void OnImGuiRender();

        // A fixed overlay inside the current window. anchor: the top right corner if alignRight,
        // otherwise the top left. expanded: the collapse state (separate per view)
        void DrawOverlay(const char* id, const ImVec2& anchor, bool alignRight, bool& expanded, float maxHeight = 0.0f);

        void SetStats(const RendererStats& stats);
        void SetFPS(float fps, float frameTime);
        // The estimate shown until the measurement is ready (the screen's refresh rate; with vertical sync the editor runs at
        // this rate): Stats does not look empty on its first frame either (259)
        void SetEstimate(float refreshHz) { m_EstimateHz = refreshHz; }
        void SetEntityCount(uint32_t count) { m_EntityCount = count; }

    private:
        void DrawContents();

        RendererStats m_Stats;
        float m_FPS = 0.0f;
        float m_FrameTime = 0.0f;
        // Shown in the title: a quarter-second average; the loading frames at startup are not counted (Stats showed a red 10 FPS at first)
        float m_ShownFPS = 0.0f, m_ShownFrameTime = 0.0f;
        float m_AccumMs = 0.0f, m_SinceStartMs = 0.0f;
        int m_AccumFrames = 0, m_GoodFrames = 0;
        float m_GoodMs = 0.0f, m_PrevFrameMs = 0.0f;   // startup: the sum of consecutive regular frames / the previous frame
        bool m_Ready = false;
        float m_EstimateHz = 0.0f;
        float m_ProvisionalMs = 0.0f;   // the frame time measured so far, shown until the settled average exists
        uint32_t m_EntityCount = 0;

        std::array<float, 120> m_FrameHistory{};
        int m_HistoryOffset = 0;
    };
}
