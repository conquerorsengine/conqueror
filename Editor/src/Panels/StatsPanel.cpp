#include "StatsPanel.h"
#include "Renderer/DynamicResolution.h"
#include <string>
#include "UI/EditorUI.h"

#include <IconsFontAwesome6.h>
#include <algorithm>
#include <cmath>

namespace Conqueror::Editor
{
    void StatsPanel::SetStats(const RendererStats& stats)
    {
        m_Stats = stats;
    }

    void StatsPanel::SetFPS(float fps, float frameTime)
    {
        m_FPS = fps;
        m_FrameTime = frameTime;
        m_FrameHistory[(size_t)m_HistoryOffset] = frameTime;
        m_HistoryOffset = (m_HistoryOffset + 1) % (int)m_FrameHistory.size();
        // Startup: the loading frames (clamped at 100 ms) are not counted; once the frames settle (four frames in a row, each at most 30
        // % off the previous) their average is shown at once (within 3 seconds at the latest). Stats used to show a red "10 FPS 100 ms"
        // at first (197); then the number stayed empty for at least half a second, no FPS was written while the image had settled (238)
        m_SinceStartMs += frameTime;
        if (!m_Ready)
        {
            // A number is always shown: until the settled average exists it is the speed measured so far (the steady frames' average, else this frame)
            m_ProvisionalMs = m_GoodFrames > 0 ? m_GoodMs / (float)m_GoodFrames : frameTime;
            const bool steady = frameTime < 99.0f && m_PrevFrameMs > 0.0f &&
                                std::fabs(frameTime - m_PrevFrameMs) <= 0.3f * std::max(frameTime, m_PrevFrameMs);
            m_PrevFrameMs = frameTime;
            if (steady)
            {
                ++m_GoodFrames;
                m_GoodMs += frameTime;
            }
            else
            {
                m_GoodFrames = 0;
                m_GoodMs = 0.0f;
            }
            if (m_GoodFrames < 4 && m_SinceStartMs < 3000.0f)
                return;
            m_Ready = true;
            m_AccumMs = 0.0f;
            m_AccumFrames = 0;
            m_ShownFrameTime = m_GoodFrames > 0 ? m_GoodMs / (float)m_GoodFrames : frameTime;
            m_ShownFPS = 1000.0f / std::max(m_ShownFrameTime, 1e-3f);
            return;
        }
        // A quarter-second average in the title (like Unreal "stat fps"): does not flicker with
        // single-frame spikes
        m_AccumMs += frameTime;
        ++m_AccumFrames;
        if (m_AccumMs >= 250.0f || (m_ShownFPS <= 0.0f && m_AccumFrames >= 3))
        {
            m_ShownFrameTime = m_AccumMs / (float)m_AccumFrames;
            m_ShownFPS = 1000.0f / std::max(m_ShownFrameTime, 1e-3f);
            m_AccumMs = 0.0f;
            m_AccumFrames = 0;
        }
    }

    void StatsPanel::OnImGuiRender()
    {
        if (ImGui::Begin("Stats"))
            DrawContents();
        ImGui::End();
    }

    void StatsPanel::DrawOverlay(const char* id, const ImVec2& anchor, bool alignRight, bool& expanded, float maxHeight)
    {
        const float width = expanded ? 250.0f : 0.0f;
        const bool measured = m_Ready && m_ShownFPS > 0.0f;
        // Only a measured speed is shown: the screen refresh rate (60) used to appear first and looked like a real 60 FPS while the
        // frames really ran at 10
        const bool ready = measured || m_ProvisionalMs > 0.0f;
        const float shownMs = measured ? m_ShownFrameTime : m_ProvisionalMs;
        const float shownFPS = shownMs > 0.0f ? 1000.0f / std::max(shownMs, 1e-3f) : 0.0f;
        const ImVec4 fpsColor = !ready ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)
                              : shownFPS >= 55.0f ? UI::Colors::Success : (shownFPS >= 30.0f ? UI::Colors::Warning : UI::Colors::Error);

        char header[96];
        if (ready)
            snprintf(header, sizeof(header), "%s  Stats   %.0f FPS  %.2f ms",
                     expanded ? ICON_FA_CHEVRON_DOWN : ICON_FA_CHEVRON_RIGHT, shownFPS, shownMs);
        else
            snprintf(header, sizeof(header), "%s  Stats", expanded ? ICON_FA_CHEVRON_DOWN : ICON_FA_CHEVRON_RIGHT);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float headerW = ImGui::CalcTextSize(header).x + style.FramePadding.x * 2.0f + 8.0f;
        const float w = std::max(width, headerW);

        ImGui::SetCursorScreenPos(ImVec2(alignRight ? anchor.x - w : anchor.x, anchor.y));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.06f, 0.065f, 0.075f, 0.86f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.08f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 4.0f));
        ImGuiChildFlags childFlags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;
        if (maxHeight > 0.0f)
            ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.0f), ImVec2(w, maxHeight));
        if (ImGui::BeginChild(id, ImVec2(w, 0.0f), childFlags, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, expanded ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : fpsColor);
            // The label changes every frame (FPS); the ID must be fixed, otherwise a label changing
            // between press and release swallows the click (Stats sometimes opened after 2-3 clicks)
            std::string headerLabel = std::string(header) + "###StatsHeader";
            if (ImGui::Button(headerLabel.c_str(), ImVec2(-1.0f, 0.0f)))
                expanded = !expanded;
            ImGui::PopStyleColor(2);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip(expanded ? "Collapse statistics" : "Expand statistics");
            if (expanded)
                DrawContents();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    void StatsPanel::DrawContents()
    {
        // Frame time graph
        float maxFrame = 1.0f;
        for (float f : m_FrameHistory) maxFrame = std::max(maxFrame, f);
        char overlay[48];
        const bool measured = m_Ready && m_ShownFPS > 0.0f;
        const float ms = measured ? m_ShownFrameTime : m_ProvisionalMs;
        const float fps = ms > 0.0f ? 1000.0f / std::max(ms, 1e-3f) : 0.0f;
        snprintf(overlay, sizeof(overlay), "%.1f FPS  (%.2f ms)", fps, ms);
        ImGui::PushStyleColor(ImGuiCol_PlotLines, UI::Colors::Accent);
        ImGui::PlotLines("##frametime", m_FrameHistory.data(), (int)m_FrameHistory.size(), m_HistoryOffset,
                         overlay, 0.0f, maxFrame * 1.2f, ImVec2(-1.0f, 42.0f));
        ImGui::PopStyleColor();

        auto row = [](const char* label, const char* fmt, auto value)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(UI::Colors::TextDim, "%s", label);
            ImGui::TableSetColumnIndex(1);
            ImGui::Text(fmt, value);
        };
        auto section = [](const char* title)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(UI::Colors::Accent, "%s", title);
        };

        {
            // Dynamic Resolution (a slow GPU lowers the internal resolution of the Game / Scene view, never below r.DynamicResolutionMin)
            bool dynamic = DynamicResolution::IsEnabled();
            if (ImGui::Checkbox("Dynamic Resolution", &dynamic))
                DynamicResolution::SetEnabled(dynamic);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("While the GPU needs more than 16 ms per frame the Game and Scene views draw at a lower internal resolution\n(temporal upscaling brings it back); a fast GPU stays at 100 %%.\nConsole: r.DynamicResolution, r.DynamicResolutionMin, r.DynamicResolutionTarget");
        }
        if (ImGui::BeginTable("##stats", 2, ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("k", ImGuiTableColumnFlags_WidthStretch, 1.2f);
            ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch, 1.0f);

            section("Rendering");
            row("Draw Calls", "%u", m_Stats.DrawCalls);
            row("Triangles", "%u", m_Stats.Triangles);
            row("Vertices", "%u", m_Stats.Vertices);
            row("Entities", "%u", m_EntityCount);
            if (DynamicResolution::Active())
                row("Dynamic Resolution", "%.0f %%", 100.0f * DynamicResolution::Scale());
            if (DynamicResolution::GpuMs() > 0.0f)
                row("GPU Time", "%.2f ms", DynamicResolution::GpuMs());
            section("3D");
            row("Meshes", "%u", m_Stats.MeshCount);
            row("Culled (off screen)", "%u", m_Stats.CulledObjects);
            row("Shadow Draws", "%u", m_Stats.ShadowDrawCalls);
            row("Lights", "%u", m_Stats.LightCount);
            section("2D");
            row("Quads", "%u", m_Stats.QuadCount);
            row("Sprites", "%u", m_Stats.SpriteCount);
            row("Text", "%u", m_Stats.TextCount);
            section("Memory");
            row("Textures", "%.2f MB", m_Stats.TextureMemory);
            row("Meshes", "%.2f MB", m_Stats.MeshMemory);
            if (m_Stats.DebugLineCount || m_Stats.DebugSolidTriangles || m_Stats.DebugTextEntries)
            {
                section("Debug Draw");
                row("Lines", "%u", m_Stats.DebugLineCount);
                row("Solid Tris", "%u", m_Stats.DebugSolidTriangles);
                row("Text", "%u", m_Stats.DebugTextEntries);
            }
            ImGui::EndTable();
        }
    }
}
