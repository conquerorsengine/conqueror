#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

// Runtime parts of the assets in the Create menu: Flipbook, Force Feedback, Touch Interface, Camera Shake, Curve Table
namespace Conqueror
{
    class Scene;
    class Texture2D;
    namespace Scripting { class NativeRegistry; }

    // Flipbook player: changes the image of the Sprite Renderer on the same object frame by frame (Unreal Paper2D
    // Flipbook)
    struct FlipbookComponent
    {
        std::string Flipbook;         // .cqflipbook
        bool Playing = true;
        float Speed = 1.0f;

        // Runtime
        float Time = 0.0f;
        int Frame = -1;
    };

    namespace AssetRuntime
    {
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void Reset();
        CQ_API void RegisterComponents();
        void RegisterNatives(Scripting::NativeRegistry* vm);

        // Touch Interface: ekran denetimleri
        struct TouchControl
        {
            std::string Name, Type;     // Joystick / Button
            glm::vec2 Center{ 0.5f };   // screen fraction (0..1, origin at the bottom left)
            float Radius = 0.08f;       // fraction of the screen height
            int AxisX = -1, AxisY = -1, Button = -1;
            glm::vec2 Knob{ 0.0f };
            bool Held = false;
        };
        CQ_API bool ActivateTouchInterface(const std::string& path);
        CQ_API void DeactivateTouchInterface();
        CQ_API std::vector<TouchControl>& ActiveTouchControls();
    }
}
