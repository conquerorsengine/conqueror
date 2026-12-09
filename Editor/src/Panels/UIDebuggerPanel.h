#pragma once

#include "Scene/Entity.h"
#include "Scene/Scene.h"

#include <deque>
#include <functional>
#include <memory>
#include <string>

// UI Debugger (199, like Unreal's Widget Reflector / Unity's UI Toolkit Debugger): the live UI tree while playing (and editing): each
// element's type, computed rectangle, visibility, raycast target, interaction state (hovered / pressed / selected / interactable), the
// keyboard / gamepad selection and the last UI events (click, value change). Clicking a row selects the element in the Hierarchy /
// Inspector; "Only hovered" shows the chain under the mouse.
namespace Conqueror::Editor
{
    class UIDebuggerPanel
    {
    public:
        void SetContext(const std::shared_ptr<Scene>& scene) { m_Context = scene; }
        void OnImGuiRender(bool* open);
        // Each frame's UI events (before GetEvents clears them during the game)
        void CollectEvents();
        std::function<void(Entity)> OnSelect;
        size_t EventCount() const { return m_Events.size(); }
        const std::deque<std::string>& Events() const { return m_Events; }

    private:
        void DrawElement(Entity e, int depth);
        std::shared_ptr<Scene> m_Context;
        std::deque<std::string> m_Events;
        bool m_OnlyHovered = false;
        char m_Filter[64] = {};
    };
}
