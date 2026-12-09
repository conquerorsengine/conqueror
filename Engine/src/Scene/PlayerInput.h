#pragma once

#include "Core/Base/Base.h"
#include "Core/Input/InputActionRuntime.h"

#include <glm/glm.hpp>

#include <string>
#include <unordered_map>
#include <vector>

// Unity Input System components:
//  - Player Input: binds an action map of an Input Actions asset (.cqinputactions, the "Actions" slot) or, if the slot is empty, of the project
//    input map (Project Settings > Input) to this player. With an asset: when an action is performed (performed; also on release
//    for Value actions) "On<Action>(value)" is sent to the scripts, or "On<Action>(x, y)" for 2D actions
//    (Send Messages: this object, Broadcast Messages: together with its children). If the map has no
//    Move / Look, "OnMove(x, y)" is produced from WASD / the arrow keys / the left stick, and "OnLook(dx, dy)" from the mouse / right stick.
//    Every player reads their own gamepad; if a Default Scheme is chosen only that scheme's bindings are used.
//  - Player Input Manager: local multiplayer: when a new gamepad (or the keyboard) presses a button a player prefab
//    is created and that device is assigned to it; "OnPlayerJoined(index)" is sent to the scripts on the manager.
namespace Conqueror
{
    class Scene;

    enum class PlayerInputBehavior : int { SendMessages = 0, None = 1, BroadcastMessages = 2 };

    struct PlayerInputComponent
    {
        // Input Actions asset (.cqinputactions); if empty the project input map (Project Settings > Input) is used
        std::string Actions;
        std::string ActionMap = "Gameplay";
        std::string DefaultScheme;        // control scheme (empty: all)
        int PlayerIndex = 0;              // okunacak gamepad (-1: yok)
        bool UseKeyboardMouse = true;     // are the keyboard + mouse this player's
        PlayerInputBehavior Behavior = PlayerInputBehavior::SendMessages;
        bool GenerateMoveLook = true;     // produce OnMove / OnLook (if the map has no Move / Look)

        // Runtime
        std::unordered_map<std::string, float> Values;
        std::unordered_map<std::string, float> Previous;
        glm::vec2 Move{ 0.0f }, Look{ 0.0f };
        glm::vec2 PrevMove{ 0.0f };
        InputActionPlayerState AssetState;   // The action states with the Actions asset (phases, interactions)
    };

    enum class PlayerJoinBehavior : int { JoinOnButtonPress = 0, Manual };

    struct PlayerInputManagerComponent
    {
        std::string PlayerPrefab;
        int MaxPlayers = 4;
        PlayerJoinBehavior JoinBehavior = PlayerJoinBehavior::JoinOnButtonPress;
        bool AllowKeyboardPlayer = true;  // a keyboard player joins with Enter / Space
        // Runtime
        std::vector<int> JoinedDevices;   // gamepad kimlikleri (-1 klavye)
        int PlayerCount = 0;
    };

    namespace PlayerInputs
    {
        // Before the scripts' Update, every game frame
        CQ_API void Update(Scene& scene);
        CQ_API float GetValue(const PlayerInputComponent& c, const std::string& action);
        CQ_API bool WasPressed(const PlayerInputComponent& c, const std::string& action);
        CQ_API bool WasReleased(const PlayerInputComponent& c, const std::string& action);
        // With the Actions asset: the action's 2D value, phase and the phase transitions this frame
        // (nullptr if none)
        CQ_API const InputActionState* FindState(const PlayerInputComponent& c, const std::string& action);
        CQ_API glm::vec2 GetVector(const PlayerInputComponent& c, const std::string& action);
        // Switch the action map / control scheme (Unity SwitchCurrentActionMap / SwitchCurrentControlScheme)
        CQ_API void SwitchMap(PlayerInputComponent& c, const std::string& map);
        CQ_API void SwitchScheme(PlayerInputComponent& c, const std::string& scheme);
        // Manager: manual joining (Manual) — returns the prefab instance (0 = failed)
        CQ_API uint32_t JoinPlayer(Scene& scene, uint32_t manager, int device);
    }

    void RegisterPlayerInputComponents();
}
