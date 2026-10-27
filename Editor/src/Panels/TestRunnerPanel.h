#pragma once

#include <functional>
#include <string>

namespace Conqueror::Editor
{
    // Window > Test Runner: lists the TestScript scripts, runs Edit Mode / Play Mode, shows the results.
    class TestRunnerPanel
    {
    public:
        void OnImGuiRender();
        bool& GetIsOpen() { return m_IsOpen; }
        // Switches to Play for the Play Mode tests (EditorLayer)
        std::function<void()> OnEnterPlay;
        std::function<void(const std::string&)> OnOpenScript;

    private:
        bool m_IsOpen = false;
        bool m_FirstDraw = true;
    };
}
