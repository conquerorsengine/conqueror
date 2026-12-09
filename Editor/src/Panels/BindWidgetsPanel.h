#pragma once

#include "Scene/Entity.h"

#include <string>
#include <vector>

// Bind Widgets (199, like the panel in Unreal UMG; not in Unity / Godot): the elements the UI scripts bound to a canvas (or to its
// elements) expect by name. Script declarations: an "@bind Button StartButton" / "@bind? Image Icon" comment (any language), C#
// [BindWidget] / [BindWidgetOptional], Java @BindWidget, a BindWidget("StartButton", "Button") call. A missing required element stops
// Play (like a compile error in Unreal); the panel marks the missing ones and creates them with one click. Opens next to the Hierarchy
// when the UI Editor opens.
namespace Conqueror::Editor
{
    struct WidgetBinding
    {
        std::string Name, Type, Script;
        bool Optional = false;
        int Status = 0;             // 0 bound, 1 missing, 2 wrong type
        std::string FoundType;
    };

    class BindWidgetsPanel
    {
    public:
        static std::vector<WidgetBinding> Scan(Entity canvas);
        // Missing required bindings (check before Play): a list of messages
        static std::vector<std::string> MissingRequired(Entity canvas);
        void OnImGuiRender(bool* open, Entity canvas);
    };
}
