#pragma once

#include "Core/Base/Base.h"

#include <string>

// Two parts of Unreal's sound attenuation settings:
//  - Occlusion: a physics ray is cast between the listener and the source; if a collider is in between, the sound is softened
//  - Sound Concurrency: the number of simultaneous sounds in the same group is limited (the oldest / farthest / quietest stops, or the new one is blocked)
namespace Conqueror
{
    class Scene;

    struct SoundOcclusionComponent
    {
        bool Enabled = true;
        float OccludedVolume = 0.3f;      // volume multiplier when fully occluded
        float InterpolationTime = 0.15f;  // transition time (s)
        float CheckInterval = 0.05f;      // ray interval (s)

        // Runtime
        float Occlusion = 0.0f;           // 0..1 (smoothed)
        bool Occluded = false;            // the last ray result
        float Gain = 1.0f;                // the volume multiplier applied to the source
        float Timer = 0.0f;
    };

    enum class ConcurrencyRule : int { StopOldest = 0, StopFarthest, StopQuietest, PreventNew };

    struct SoundConcurrencyComponent
    {
        std::string Group = "Default";
        int MaxCount = 4;
        ConcurrencyRule Rule = ConcurrencyRule::StopOldest;

        // Runtime
        double StartTime = -1.0;          // the moment it started playing (game time)
        int Stopped = 0;                  // the number of times it was stopped by the limit
    };

    // Sound Settings: binds the audio assets to an Audio Source (Unreal Sound Attenuation / Class / Concurrency, Reverb
    // Effect)
    struct SoundSettingsComponent
    {
        std::string Attenuation;          // .cqattenuation
        std::string SoundClass;           // .cqsoundclass
        std::string Concurrency;          // .cqconcurrency
        std::string Reverb;               // .cqreverb

        // Runtime
        float Gain = 1.0f, Pitch = 1.0f;  // the Sound Class chain + the active Sound Mixes
        std::string AppliedReverb;
    };

    // Sound Mix: temporarily changes the volume of Sound Classes (Push / Pop)
    namespace SoundMixes
    {
        CQ_API bool Push(const std::string& path);
        CQ_API bool Pop(const std::string& path);
        CQ_API void Clear();
    }

    // Dialogue Wave: voice-over + subtitle
    namespace Dialogue
    {
        CQ_API bool Play(const std::string& path, float volume = 1.0f);
        // The subtitle to show now (empty if none)
        CQ_API bool GetSubtitle(std::string& speaker, std::string& text);
        CQ_API void Clear();
    }

    namespace AudioOcclusion
    {
        // In game mode, before the audio sources are updated
        CQ_API void Update(Scene& scene, float dt, double time);
        CQ_API float GainOf(Scene& scene, uint32_t entity);
    }

    void RegisterAudioOcclusionComponents();
}
