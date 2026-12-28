#pragma once

#include "Core/Base/Base.h"
#include "Timestep.h"

namespace Conqueror
{
    // Global time management (time scale, pause, etc.)
    class CQ_API TimeManager
    {
    public:
        static void Init();
        static void Update(float deltaTime);
        
        // Time scale (slow-motion/fast-forward)
        static void SetTimeScale(float scale);
        static float GetTimeScale() { return s_TimeScale; }
        
        // Pause/Resume
        static void Pause();
        static void Resume();
        static bool IsPaused() { return s_Paused; }
        
        // Scaled time (affected by time scale and pause)
        static float GetDeltaTime() { return s_ScaledDeltaTime; }
        static float GetUnscaledDeltaTime() { return s_UnscaledDeltaTime; }
        
        // Total time since start
        static float GetTime() { return (float)s_Time; }
        // The automation's time_set: the time the time-driven effects read (water waves, shader time) set to a known value, so two recordings
        // made at different moments of a run see the same animation phase
        static void SetTime(float t) { s_Time = t; }
        static float GetUnscaledTime() { return (float)s_UnscaledTime; }
        
        // Frame count
        static uint64_t GetFrameCount() { return s_FrameCount; }
        
        // Fixed timestep (physics)
        static void SetFixedTimestep(float timestep);
        static float GetFixedTimestep() { return s_FixedTimestep; }
        
        // Maximum allowed delta time (prevent spiral of death)
        static void SetMaxDeltaTime(float maxDelta);
        static float GetMaxDeltaTime() { return s_MaxDeltaTime; }
        
        // Smooth delta time (exponential moving average)
        static float GetSmoothDeltaTime() { return s_SmoothDeltaTime; }
        static void SetDeltaSmoothingFactor(float factor);

        // Offline capture (Unity Time.captureDeltaTime): while > 0 every frame advances by exactly this much instead of the real time
        // (a film capture does not stutter even on a slow machine; 0 = off)
        // Time.captureDeltaTime: fixed-step capture. The frame it is turned on in is converted to the capture step too (automation starts
        // the capture at the start of the frame, before the scene update: that frame is fixed-step too, every run gives the same frames)
        static void SetCaptureDeltaTime(float dt);
        static float GetCaptureDeltaTime() { return s_CaptureDeltaTime; }
        
    private:
        static float s_TimeScale;
        static bool s_Paused;
        
        static float s_ScaledDeltaTime;
        static float s_UnscaledDeltaTime;
        
        // 64 bit: added up in 32 bit the game time ran 2 % too fast after eight hours (the step of a frame is rounded to the precision of the sum)
        static double s_Time;
        static double s_UnscaledTime;
        
        static uint64_t s_FrameCount;
        
        static float s_FixedTimestep;
        static float s_MaxDeltaTime;
        
        static float s_SmoothDeltaTime;
        static float s_DeltaSmoothingFactor;
        static float s_CaptureDeltaTime;
    };
}
