#include "TimeManager.h"
#include "Core/Logging/Log.h"
#include <algorithm>
#include <cstdlib>

namespace Conqueror
{
    float TimeManager::s_TimeScale = 1.0f;
    bool TimeManager::s_Paused = false;
    
    float TimeManager::s_ScaledDeltaTime = 0.0f;
    float TimeManager::s_UnscaledDeltaTime = 0.0f;
    
    double TimeManager::s_Time = 0.0;
    double TimeManager::s_UnscaledTime = 0.0;
    
    uint64_t TimeManager::s_FrameCount = 0;
    
    float TimeManager::s_FixedTimestep = 0.02f; // 50 FPS
    float TimeManager::s_MaxDeltaTime = 0.1f;   // 10 FPS minimum
    
    float TimeManager::s_SmoothDeltaTime = 0.0f;
    float TimeManager::s_DeltaSmoothingFactor = 0.1f;
    float TimeManager::s_CaptureDeltaTime = 0.0f;

    void TimeManager::Init()
    {
        s_TimeScale = 1.0f;
        s_Paused = false;
        s_ScaledDeltaTime = 0.0f;
        s_UnscaledDeltaTime = 0.0f;
        s_Time = 0.0;
        s_UnscaledTime = 0.0;
        s_FrameCount = 0;
        s_SmoothDeltaTime = 0.0f;

        // CQ_FIXED_FPS=60 (Unreal: -UseFixedTimeStep -FPS=60): every frame advances the game by 1/60 s however long it took. For tests on a machine
        // without a graphics card: what moves is at the same place in the same frame as on a fast one
        if (const char* fps = std::getenv("CQ_FIXED_FPS"); fps && std::atof(fps) > 0.0)
        {
            s_CaptureDeltaTime = (float)(1.0 / std::atof(fps));
            CQ_CORE_INFO("[Time] Fixed step: every frame advances {0} s (CQ_FIXED_FPS)", s_CaptureDeltaTime);
        }

        CQ_CORE_INFO("TimeManager initialized");
    }

    void TimeManager::Update(float deltaTime)
    {
        // Offline recording: fixed step
        if (s_CaptureDeltaTime > 0.0f)
            deltaTime = s_CaptureDeltaTime;
        // Clamp delta time
        s_UnscaledDeltaTime = std::min(deltaTime, s_MaxDeltaTime);
        
        // Apply time scale and pause
        if (s_Paused)
        {
            s_ScaledDeltaTime = 0.0f;
        }
        else
        {
            s_ScaledDeltaTime = s_UnscaledDeltaTime * s_TimeScale;
        }
        
        // Update total time
        s_Time += s_ScaledDeltaTime;
        s_UnscaledTime += s_UnscaledDeltaTime;
        
        // Smooth delta time (exponential moving average)
        if (s_SmoothDeltaTime == 0.0f)
        {
            s_SmoothDeltaTime = s_ScaledDeltaTime;
        }
        else
        {
            s_SmoothDeltaTime = s_SmoothDeltaTime * (1.0f - s_DeltaSmoothingFactor) + 
                                s_ScaledDeltaTime * s_DeltaSmoothingFactor;
        }
        
        s_FrameCount++;
    }

    void TimeManager::SetCaptureDeltaTime(float dt)
    {
        const bool starting = s_CaptureDeltaTime <= 0.0f && dt > 0.0f;
        s_CaptureDeltaTime = dt > 0.0f ? dt : 0.0f;
        if (!starting || s_FrameCount == 0)
            return;
        s_Time -= s_ScaledDeltaTime;
        s_UnscaledTime -= s_UnscaledDeltaTime;
        s_UnscaledDeltaTime = std::min(s_CaptureDeltaTime, s_MaxDeltaTime);
        s_ScaledDeltaTime = s_Paused ? 0.0f : s_UnscaledDeltaTime * s_TimeScale;
        s_Time += s_ScaledDeltaTime;
        s_UnscaledTime += s_UnscaledDeltaTime;
    }

    void TimeManager::SetTimeScale(float scale)
    {
        s_TimeScale = std::max(0.0f, scale);
        CQ_CORE_INFO("Time scale set to: {0}", s_TimeScale);
    }

    void TimeManager::Pause()
    {
        s_Paused = true;
        CQ_CORE_INFO("Time paused");
    }

    void TimeManager::Resume()
    {
        s_Paused = false;
        CQ_CORE_INFO("Time resumed");
    }

    void TimeManager::SetFixedTimestep(float timestep)
    {
        s_FixedTimestep = timestep;
        CQ_CORE_INFO("Fixed timestep set to: {0}s ({1} FPS)", timestep, 1.0f / timestep);
    }

    void TimeManager::SetMaxDeltaTime(float maxDelta)
    {
        s_MaxDeltaTime = maxDelta;
        CQ_CORE_INFO("Max delta time set to: {0}s", maxDelta);
    }

    void TimeManager::SetDeltaSmoothingFactor(float factor)
    {
        s_DeltaSmoothingFactor = std::clamp(factor, 0.0f, 1.0f);
    }
}
