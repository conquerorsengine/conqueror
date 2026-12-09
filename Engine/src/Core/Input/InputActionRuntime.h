#pragma once

#include "Core/Base/Base.h"
#include "Core/Input/InputActionAssets.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Input Actions runtime (the Unity Input System behaviour):
//  - Controls are read from the player's devices (keyboard + mouse and / or their own gamepad); the default Stick Deadzone
//    (0.125 .. 0.925) is applied to the gamepad sticks as in Unity.
//  - With several bindings the most actuated control drives the action (Unity's conflict resolution).
//  - Phases: Waiting -> Started -> Performed -> Canceled. A Value action: Started + Performed when the control first moves,
//    Performed on every value change, Canceled when released; a Button action: Started + Performed when it passes the press
//    point (0.5), Canceled when it drops below the release point (0.375); Pass Through: Performed on every change.
//  - Interactions (Hold, Tap, Slow Tap, Multi Tap, Press) on the binding or the action; with several interactions the first one to start
//    drives the action, and if it is canceled the next started interaction takes over.
namespace Conqueror
{
    enum class InputActionPhase : int { Disabled = 0, Waiting, Started, Performed, Canceled };

    // The devices the player can read
    struct InputDeviceFilter
    {
        bool KeyboardMouse = true;
        int Gamepad = 0;   // >= 0: that gamepad, -1: none, -2: every connected gamepad
    };

    struct InputActionEvent
    {
        std::string Action;
        InputActionPhase Phase = InputActionPhase::Waiting;
        glm::vec2 Value{ 0.0f };
        bool Vector = false;
        InputActionKind Kind = InputActionKind::Button;
    };

    struct InputInteractionState
    {
        InputActionPhase Phase = InputActionPhase::Waiting;
        bool Pressed = false;
        bool Performed = false;
        float PressTime = -1.0f;
        float ReleaseTime = -1.0f;
        int Taps = 0;
    };

    struct InputActionState
    {
        InputActionPhase Phase = InputActionPhase::Waiting;
        glm::vec2 Value{ 0.0f };
        float Magnitude = 0.0f;
        bool Vector = false;
        bool Pressed = false;              // above the press point
        bool PressedThisFrame = false, ReleasedThisFrame = false;
        bool StartedThisFrame = false, PerformedThisFrame = false, CanceledThisFrame = false;
        float StartTime = -1.0f;
        float Duration = 0.0f;             // the last Started -> Performed / Canceled duration
        int ActiveInteraction = -1;
        std::string InteractionSource;     // the driven interaction definition (from the binding or the action)
        std::vector<InputInteractionState> Interactions;
        bool Initialized = false;
    };

    struct InputActionPlayerState
    {
        std::string Asset, Map, Scheme;
        uint64_t Stamp = 0;
        std::unordered_map<std::string, InputActionState> Actions;
        void Reset()
        {
            Actions.clear();
            Stamp = 0;
        }
    };

    namespace InputActionRuntime
    {
        CQ_API bool DeviceAvailable(const std::string& device, const InputDeviceFilter& devices);
        // Control value: (x, y) for 2D controls, x for the others
        CQ_API glm::vec2 ReadControl(const InputControlInfo& control, const InputDeviceFilter& devices);
        CQ_API glm::vec2 ApplyProcessors(const std::string& processors, glm::vec2 value, bool vector);
        // Evaluate all actions of the map; the events (Started / Performed / Canceled) are added to events in order
        CQ_API void Evaluate(const InputActionMapDef& map, const std::string& scheme, const InputDeviceFilter& devices, float time,
                             InputActionPlayerState& state, std::vector<InputActionEvent>* events);
        CQ_API const char* PhaseName(InputActionPhase phase);
        // Input time (seconds, independent of the game's time scale; in Unity input is measured in real
        // time)
        CQ_API float Now();

        // Project-wide Actions (Project Settings > Input): every frame all maps, keyboard + mouse + every gamepad
        CQ_API void SetProjectWideAsset(const std::string& path);
        CQ_API const std::string& GetProjectWideAsset();
        CQ_API void UpdateProjectWide();
        // "Jump" (the first matching map) or "Player/Jump"
        CQ_API const InputActionState* FindProjectWide(const std::string& action);
    }
}
