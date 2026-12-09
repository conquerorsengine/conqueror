#include "GameInput.h"
#include "Input.h"

#include <algorithm>
#include <cmath>

namespace Conqueror
{
    namespace
    {
        struct State
        {
            bool Fed = false;
            GameInput::Frame Current;
            GameInput::Frame Previous;
        };

        State& S()
        {
            static State s;
            return s;
        }

        int s_Quiet = 0;    // number of frames the mouse delta is suppressed (a cursor lock transition, coming back from an invalid position)
        int s_ConsumeFrames = 0;                              // ConsumeHeldButtons: the ones seen held within this many frames
                                                              // (a click may be seen in GLFW a frame before
                                                              // ImGui)
        bool s_Consumed[GameInput::ButtonCount] = {};         // keys that do not go to the game until released

        bool ValidKey(KeyCode key) { return (int)key >= 0 && (int)key < GameInput::KeyCount; }
        bool ValidButton(MouseCode b) { return (int)b >= 0 && (int)b < GameInput::ButtonCount; }
    }

    void GameInput::Feed(const Frame& frame)
    {
        auto& s = S();
        s.Previous = s.Fed ? s.Current : frame;
        s.Current = frame;
        // The cursor was locked / released: no mouse motion this frame (GLFW may centre the cursor
        // on the first event after the lock: two frames)
        static uint32_t s_Epoch = 0;
        if (Input::GetCursorModeEpoch() != s_Epoch)
        {
            s_Epoch = Input::GetCursorModeEpoch();
            s_Quiet = 2;
        }
        if (s_Quiet > 0)
        {
            --s_Quiet;
            s.Previous.MousePosition = frame.MousePosition;
        }
        // Without focus the keys do not go to the game; the mouse only takes presses that started
        // over the view
        if (!frame.KeyboardFocus)
            for (bool& k : s.Current.Keys) k = false;
        for (int b = 0; b < ButtonCount; ++b)
        {
            const bool startedOutside = frame.Buttons[b] && !s.Previous.Buttons[b] && !frame.MouseHover;
            if (startedOutside)
                s.Current.Buttons[b] = false;
        }
        if (!frame.MouseHover)
            s.Current.Scroll = 0.0f;
        // The click that locks again (and what is held with it) does not go to the game until
        // released
        for (int b = 0; b < ButtonCount; ++b)
        {
            if (s_ConsumeFrames > 0 && frame.Buttons[b])
                s_Consumed[b] = true;
            else if (!frame.Buttons[b])
                s_Consumed[b] = false;
            if (s_Consumed[b])
                s.Current.Buttons[b] = false;
        }
        if (s_ConsumeFrames > 0)
            --s_ConsumeFrames;
        // The cursor lock the game wants was released by the user (Esc): the game does not see the mouse; the free
        // cursor does not turn the camera, clicks in the editor do not fire
        if (Input::IsCursorReleased())
        {
            s.Previous.MousePosition = frame.MousePosition;
            for (bool& b : s.Current.Buttons) b = false;
            s.Current.Scroll = 0.0f;
        }
        s.Fed = true;
    }

    void GameInput::ConsumeHeldButtons()
    {
        s_ConsumeFrames = 4;
    }

    void GameInput::SuppressMouseDelta(int frames)
    {
        s_Quiet = std::max(s_Quiet, frames);
    }

    void GameInput::StopFeeding()
    {
        S().Fed = false;
    }

    bool GameInput::IsFed()
    {
        return S().Fed;
    }

    bool GameInput::IsKeyHeld(KeyCode key)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsKeyPressed(key);
        return ValidKey(key) && s.Current.Keys[(int)key];
    }

    bool GameInput::IsKeyDown(KeyCode key)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsKeyDown(key);
        return ValidKey(key) && s.Current.Keys[(int)key] && !s.Previous.Keys[(int)key];
    }

    bool GameInput::IsKeyUp(KeyCode key)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsKeyUp(key);
        return ValidKey(key) && !s.Current.Keys[(int)key] && s.Previous.Keys[(int)key];
    }

    bool GameInput::IsMouseHeld(MouseCode button)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsMouseButtonPressed(button);
        return ValidButton(button) && s.Current.Buttons[(int)button];
    }

    bool GameInput::IsMouseDown(MouseCode button)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsMouseButtonDown(button);
        return ValidButton(button) && s.Current.Buttons[(int)button] && !s.Previous.Buttons[(int)button];
    }

    bool GameInput::IsMouseUp(MouseCode button)
    {
        auto& s = S();
        if (!s.Fed) return Input::IsMouseButtonUp(button);
        return ValidButton(button) && !s.Current.Buttons[(int)button] && s.Previous.Buttons[(int)button];
    }

    glm::vec2 GameInput::GetMousePosition()
    {
        auto& s = S();
        return s.Fed ? s.Current.MousePosition : Input::GetMousePosition();
    }

    glm::vec2 GameInput::GetMouseDelta()
    {
        auto& s = S();
        glm::vec2 d = s.Fed ? s.Current.MousePosition - s.Previous.MousePosition : Input::GetMouseDelta();
        // An infinite / meaningless delta (an invalid cursor position) never goes to the game
        if (!std::isfinite(d.x) || !std::isfinite(d.y) || std::fabs(d.x) > 1.0e5f || std::fabs(d.y) > 1.0e5f)
            return glm::vec2(0.0f);
        return d;
    }

    float GameInput::GetScroll()
    {
        auto& s = S();
        return s.Fed ? s.Current.Scroll : Input::GetMouseScrollDelta();
    }
}
