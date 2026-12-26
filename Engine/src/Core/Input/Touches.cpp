#include "Core/Input/Touches.h"

#include <algorithm>
#include <mutex>

namespace Conqueror
{
    namespace
    {
        std::mutex s_Mutex;                  // iOS feeds from UIKit's callbacks, the game may run on another thread
        std::vector<TouchPoint> s_Events;    // not seen by a frame yet
        std::vector<TouchPoint> s_Touches;

        bool Over(TouchPhase p) { return p == TouchPhase::Ended || p == TouchPhase::Canceled; }
    }

    void Touches::Feed(int id, float x, float y, TouchPhase phase)
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        s_Events.push_back({ id, { x, y }, glm::vec2(0.0f), phase });
    }

    void Touches::NewFrame()
    {
        std::erase_if(s_Touches, [](const TouchPoint& t) { return Over(t.Phase); });
        for (TouchPoint& t : s_Touches)
        {
            t.Delta = glm::vec2(0.0f);
            t.Phase = TouchPhase::Stationary;
        }
        std::lock_guard<std::mutex> lock(s_Mutex);
        std::vector<TouchPoint> later;
        for (const TouchPoint& e : s_Events)
        {
            // What follows an event that waits for the next frame waits with it (the order of one finger's events stays)
            const bool waits = std::any_of(later.begin(), later.end(), [&](const TouchPoint& l) { return l.Id == e.Id; });
            auto it = std::find_if(s_Touches.begin(), s_Touches.end(), [&](const TouchPoint& t) { return t.Id == e.Id; });
            if (waits)
                later.push_back(e);
            else if (it == s_Touches.end())
            {
                if (!Over(e.Phase))
                    s_Touches.push_back({ e.Id, e.Position, glm::vec2(0.0f), TouchPhase::Began });
            }
            else if (Over(it->Phase) || (it->Phase == TouchPhase::Began && Over(e.Phase)))
                later.push_back(e);
            else
            {
                it->Delta += e.Position - it->Position;
                it->Position = e.Position;
                if (Over(e.Phase))
                    it->Phase = e.Phase;
                else if (it->Phase == TouchPhase::Stationary && it->Delta != glm::vec2(0.0f))
                    it->Phase = TouchPhase::Moved;
            }
        }
        s_Events = std::move(later);
    }

    const std::vector<TouchPoint>& Touches::Get() { return s_Touches; }

    const char* Touches::PhaseName(TouchPhase phase)
    {
        switch (phase)
        {
            case TouchPhase::Began: return "Began";
            case TouchPhase::Moved: return "Moved";
            case TouchPhase::Stationary: return "Stationary";
            case TouchPhase::Ended: return "Ended";
            default: return "Canceled";
        }
    }
}
