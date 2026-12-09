#pragma once

#include "Core/Base/Base.h"
#include "Scene/Entity.h"

#include <string>

// Property Binding (199, Unreal UMG "Bind" / Unity 6 data binding): a property of a UI element is bound to a component field of
// another entity and read from it every frame (e.g. Text <- "Player.Health.Current", Slider Value <- "Player.Health.Current").
// The source path is "<Entity>.<Component>.<Field>"; the component and field may be written with their Inspector names or their
// script / YAML names.
namespace Conqueror
{
    class Scene;

    struct UIBindingComponent
    {
        std::string Text;           // the UI Text's text
        std::string Format = "{0}"; // Text format: {0} the source value
        std::string Value;          // Slider / Scrollbar value
        std::string Fill;           // Image Fill Amount (0..1)
        std::string Color;          // the Image / Text colour (r g b a)
        std::string Active;         // is the element visible (bool)
        std::string Interactable;   // is the selectable element interactable (bool)
    };

    namespace UIBindings
    {
        // Resolve the source path: the value text (false if not found, error the reason)
        CQ_API bool Resolve(Scene& scene, const std::string& source, std::string& value, std::string* error = nullptr);
        // Update the bound properties from the sources (before the UI layout, every frame)
        CQ_API void Update(Scene& scene);
        void RegisterComponents();
    }
}
