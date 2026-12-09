#pragma once

#include "Core/Base/Base.h"
#include "Core/KeyCodes.h"
#include "Core/MouseCodes.h"

#include <glm/glm.hpp>

namespace Conqueror
{
    // The input game scripts see. In the editor it is fed every frame (Feed): the keyboard / mouse go to
    // the game only while the game view is focused / the mouse is over it (as in Unity), positions are in
    // the same screen space as the viewport bounds, and input injected by automation is visible too. If it
    // is not fed (a standalone player), Input (GLFW) is used directly.
    class CQ_API GameInput
    {
    public:
        static constexpr int KeyCount = 512;
        static constexpr int ButtonCount = 8;

        struct Frame
        {
            bool Keys[KeyCount] = {};          // indexed by GLFW key code
            bool Buttons[ButtonCount] = {};
            glm::vec2 MousePosition{ 0.0f };   // screen space (the same as the viewport bounds)
            float Scroll = 0.0f;
            bool KeyboardFocus = false;        // do keys go to the game
            bool MouseHover = false;           // do new clicks go to the game
        };

        // Editor: once per frame (before the scene update)
        static void Feed(const Frame& frame);
        // Feed from ImGui input (the editor's game view, a built game; automation input arrives this way
        // too)
        static void FeedFromImGui(bool keyboardFocus, bool mouseHover);
        // Stop feeding (back to standalone player behaviour)
        static void StopFeeding();
        // Called during the ImGui frame (between NewFrame and EndFrame): keeps the single-frame inputs (the
        // wheel)
        static void CaptureImGuiFrameInput();
        // The mouse delta is zero on the next frames (so a position jump does not go to the game)
        static void SuppressMouseDelta(int frames = 1);
        // The mouse buttons held now do not go to the game until released (so the click that locks the cursor
        // again does not fire the weapon)
        static void ConsumeHeldButtons();
        static bool IsFed();

        // ImGuiKey -> GLFW key code (-1: no match); for key binding UIs
        static int KeyCodeFromImGuiKey(int imguiKey);
        static bool IsKeyHeld(KeyCode key);
        static bool IsKeyDown(KeyCode key);       // pressed this frame
        static bool IsKeyUp(KeyCode key);         // released this frame
        static bool IsMouseHeld(MouseCode button);
        static bool IsMouseDown(MouseCode button);
        static bool IsMouseUp(MouseCode button);
        static glm::vec2 GetMousePosition();
        static glm::vec2 GetMouseDelta();
        static float GetScroll();
    };
}
