#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Conqueror
{
    // Audio Random Container (Unity 2023 Audio Random Container): picks a clip from the list on every play
    // (footsteps, gunshots, ambience). Assigned to an Audio Source's Clip slot. The volume / pitch may change
    // randomly each time; with Automatic triggering the source plays a new clip by itself at intervals.
    struct AudioRandomContainerAsset
    {
        std::vector<std::string> Clips;   // project-relative audio files
        float VolumeDb = 0.0f;
        float VolumeRandomDb = 0.0f;      // +- range (dB)
        float PitchSemitones = 0.0f;
        float PitchRandomSemitones = 0.0f;// +- range (semitones)
        int Mode = 2;                     // 0 Sequential, 1 Shuffle, 2 Random
        int AvoidRepeat = 1;              // Random: the last N clips are not picked again
        int Trigger = 0;                  // 0 Manual (with Play), 1 Automatic (by interval)
        float Interval = 1.0f;            // Automatic: seconds
        float IntervalRandom = 0.0f;      // +- seconds
        int Count = 0;                    // Automatic: how many times (0 = unlimited)
    };

    namespace AudioRandomContainers
    {
        constexpr const char* Extension = ".cqaudiorandom";
        CQ_API bool IsAsset(const std::string& path);
        CQ_API bool Load(const std::string& path, AudioRandomContainerAsset& out);
        CQ_API bool Save(const std::string& path, const AudioRandomContainerAsset& asset);

        struct Pick
        {
            std::string Clip;
            float VolumeScale = 1.0f;
            float PitchScale = 1.0f;
            bool Loop = false;      // Sound Cue: the Looping node
        };
        // The next clip (owner: the order / shuffle / history state per source)
        CQ_API bool Next(const std::string& path, uint64_t owner, Pick& out);
        CQ_API void Reset(uint64_t owner);
        CQ_API void ResetAll();   // at game start: the orders start over
        // Automatic trigger interval (random deviation included)
        CQ_API float NextInterval(const AudioRandomContainerAsset& asset);
    }
}
