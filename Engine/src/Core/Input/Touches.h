#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <vector>

namespace Conqueror
{
    enum class TouchPhase { Began, Moved, Stationary, Ended, Canceled };

    struct TouchPoint
    {
        int Id = 0;                          // the same for one finger from Began to Ended
        glm::vec2 Position{ 0.0f };          // window pixels, like the mouse position
        glm::vec2 Delta{ 0.0f };             // since the last frame
        TouchPhase Phase = TouchPhase::Began;
    };

    // The fingers on the screen (Unity Input.touches, Unreal GetInputTouchState). The first finger is the left mouse button as well, so a
    // game made for the mouse works on a phone; two-finger gestures (pinch, twist) read the fingers from here. Android and iOS feed it
    class CQ_API Touches
    {
    public:
        // From the platform's event handler, at any moment; scripts see it from the next frame on
        static void Feed(int id, float x, float y, TouchPhase phase);
        // Once per frame, before the scripts (Input::Update). Every phase is visible for one frame, also when a finger came and went
        // between two frames
        static void NewFrame();
        static const std::vector<TouchPoint>& Get();   // in the order the fingers came
        static const char* PhaseName(TouchPhase phase);
    };
}
