#pragma once

// Unity uGUI equivalents (item 20: components that are in Unity but not in the engine): Toggle
// Group
#include "Core/Base/Base.h"
#include "UI/UIComponents.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

namespace Conqueror
{
    class Scene;
    class Entity;

    // Toggle Group (Unity): only one of the toggles under it (those whose Group field is 0) is on at a time. With Allow Switch Off off,
    // clicking the toggle that is on does not turn it off (one choice always stays in the group)
    struct ToggleGroupComponent
    {
        bool AllowSwitchOff = false;
    };

    // Physics Raycaster (Unity): while this component is on the camera and the mouse is not over a UI element, a ray is cast from the camera
    // to the mouse; the object of the 3D collider hit (or its nearest ancestor with an Event Trigger) gets Pointer Enter / Exit / Down / Up /
    // Click / Drag / Scroll
    struct PhysicsRaycasterComponent
    {
        uint32_t EventMask = 0xFFFFFFFFu;   // the layers the ray can hit
        float MaxRayDistance = 0.0f;        // 0: the camera's far plane
    };

    // Physics 2D Raycaster (Unity): the same for 2D colliders (the collider at the mouse's point in the world)
    struct Physics2DRaycasterComponent
    {
        uint32_t EventMask = 0xFFFFFFFFu;
    };

    // On-Screen Stick (Unity Input System): added to a UI image; when pressed and dragged the image slides within Movement Range and
    // drives the virtual gamepad's left / right stick (-1..1); it returns to its place when released. Player input (Player Input,
    // actions) reads it like a gamepad
    enum class OnScreenStickControl : int { LeftStick = 0, RightStick };
    enum class OnScreenButtonControl : int
    {
        South = 0, East, West, North, LeftShoulder, RightShoulder, Select, Start, Guide, LeftStickPress, RightStickPress,
        DpadUp, DpadRight, DpadDown, DpadLeft
    };

    struct OnScreenStickComponent
    {
        float MovementRange = 50.0f;   // canvas units
        OnScreenStickControl Control = OnScreenStickControl::LeftStick;
        // Runtime
        bool Held = false;
        glm::vec2 PressPos{ 0.0f };
        glm::vec2 StartPos{ 0.0f };
    };

    // On-Screen Button (Unity Input System): the virtual gamepad button is held while the UI
    // element is pressed
    struct OnScreenButtonComponent
    {
        OnScreenButtonControl Button = OnScreenButtonControl::South;   // GLFW gamepad button order
        bool Held = false;             // runtime
    };

    struct UIInputState;

    // Selectable (Unity): makes any UI element (image, text) interactive: a colour or scale transition on hover / press, selectable in
    // keyboard / gamepad navigation. The events go to the Event Trigger on the same object
    struct UISelectableComponent
    {
        UISelectableState Selectable;
    };

    namespace UIExtras
    {
        // On-screen controls (On-Screen Stick / Button): every frame with the UI element under the pointer (hovered). Result: is
        // one of them pressed (while pressed the virtual gamepad does not drive UI navigation / Submit: in Unity touching a control
        // clears the UI selection)
        bool UpdateOnScreenControls(Scene& scene, const UIInputState& input, entt::entity hovered);
        // The world object under the mouse (if the primary camera has a Physics / Physics 2D Raycaster). mouse: pixels,
        // bottom-left origin
        entt::entity WorldPointerTarget(Scene& scene, const glm::vec2& screenSize, const glm::vec2& mouse);
        void RegisterComponents();
        // The group the toggle belongs to: itself or its nearest ancestor (with a Toggle Group component); otherwise
        // entt::null
        entt::entity FindToggleGroup(Scene& scene, entt::entity toggle);
        // The toggle was clicked / submitted: if it has a group the others in the group turn off. Result:
        // did the toggle change
        bool ClickToggle(Scene& scene, entt::entity toggle);
    }
}
