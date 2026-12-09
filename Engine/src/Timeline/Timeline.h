#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    // A sequencing asset like Unity Timeline (.cqtimeline). Tracks are bound to a scene entity
    // (PlayableDirector bindings) and evaluated over time.
    enum class TimelineTrackType : uint8_t
    {
        Activation = 0,   // the entity is active during the clips
        Transform,        // position / rotation / scale keys
        Property,         // keys of any component field (float / vec / colour)
        Audio,            // ses klipleri
        Signal,           // markers: call a script method
        Animation,        // drives the Animator clip index and time
        Playable,         // Playable Asset / behaviour script clips (OnClipStart, OnClipUpdate, OnClipStop)
        Count
    };

    enum class KeyInterpolation : uint8_t { Smooth = 0, Linear, Constant };

    struct TimelineKey
    {
        float Time = 0.0f;
        glm::vec4 Value{ 0.0f };
        KeyInterpolation Interp = KeyInterpolation::Smooth;
    };

    // Transform track: "Position", "Rotation" (degrees), "Scale"; property track: a single channel
    // ("Value")
    struct TimelineChannel
    {
        std::string Name;
        std::vector<TimelineKey> Keys;   // sorted by time
    };

    struct TimelineClip
    {
        float Start = 0.0f;
        float Duration = 1.0f;
        std::string Name;
        std::string Asset;               // a sound file or a Playable Asset / script (project-relative)
        float Volume = 1.0f;
        float Speed = 1.0f;
        float ClipIn = 0.0f;             // the start inside the source (s)
        int AnimationIndex = 0;          // Animation track: the model clip index
        bool Loop = true;                // Animation: wraps to the start when the clip ends; false: stays on the last frame (sitting, opening ...)
        float End() const { return Start + Duration; }
    };

    struct TimelineMarker
    {
        float Time = 0.0f;
        std::string Method;              // a script method on the bound entity
        std::string Argument;            // an optional text argument
        std::string Signal;              // Signal asset (.cqsignal): the bound object's Signal Receiver reacts
    };

    struct TimelineTrack
    {
        std::string Name = "Track";
        TimelineTrackType Type = TimelineTrackType::Transform;
        bool Muted = false;
        bool Locked = false;
        int PostPlayback = 0;            // Activation: 0 as is, 1 active, 2 inactive
        std::string Component;           // Property: the component type name ("PointLightComponent")
        std::string Field;               // Property: the field name ("Intensity")
        std::vector<TimelineChannel> Channels;
        std::vector<TimelineClip> Clips;
        std::vector<TimelineMarker> Markers;

        TimelineChannel* FindChannel(const std::string& name);
        const TimelineChannel* FindChannel(const std::string& name) const;
        TimelineChannel& GetOrAddChannel(const std::string& name);
    };

    struct CQ_API TimelineAsset
    {
        float Duration = 5.0f;
        float FrameRate = 60.0f;
        std::vector<TimelineTrack> Tracks;

        float ContentEnd() const;        // the last clip / key / marker
        bool Save(const std::filesystem::path& path, std::string* error = nullptr) const;
        static std::shared_ptr<TimelineAsset> Load(const std::filesystem::path& path, std::string* error = nullptr);

        static const char* TrackTypeName(TimelineTrackType type);
    };

    // Evaluate the channel at time t (fallback if there are no keys)
    CQ_API glm::vec4 EvaluateChannel(const TimelineChannel& channel, float t, const glm::vec4& fallback);
    // Add / update a key (overwrites if one exists at the same time within ± half a frame)
    CQ_API void SetKey(TimelineChannel& channel, float time, const glm::vec4& value, float frameRate, KeyInterpolation interp = KeyInterpolation::Smooth);
}
