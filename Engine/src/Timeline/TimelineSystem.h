#pragma once

#include "Core/Base/Base.h"
#include "Timeline/Timeline.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
    class Entity;

    // Unity: PlayableDirector - plays a timeline and binds its tracks to scene entities
    struct PlayableDirectorComponent
    {
        std::string Timeline;            // .cqtimeline (project-relative)
        bool PlayOnAwake = true;
        int WrapMode = 0;                // 0 Hold (stays on the last frame), 1 Loop, 2 None (stops and returns to the start)
        float Speed = 1.0f;
        std::vector<uint64_t> Bindings;  // entity UUID per track (0 = this entity)

        // Runtime (not serialised)
        double Time = 0.0;
        bool Playing = false;
        bool Started = false;
        double LastSignalTime = -1.0;
    };

    class CQ_API TimelineSystem
    {
    public:
        // Game: PlayOnAwake, advancing time, evaluation, signals, audio
        static void Update(Scene& scene, float dt);
        // Editor preview / script: evaluate at a given time (no signals / audio)
        static void Evaluate(Scene& scene, Entity director, double time);
        // Evaluate with the given asset (being edited, possibly unsaved)
        static void Evaluate(Scene& scene, Entity director, const TimelineAsset& asset, double time);

        static void Play(Scene& scene, Entity director);
        static void Pause(Scene& scene, Entity director);
        static void Stop(Scene& scene, Entity director);
        static void SetTime(Scene& scene, Entity director, double time);

        // A cached asset (reloaded when the file changes)
        static std::shared_ptr<TimelineAsset> GetAsset(const std::string& path);
        static void InvalidateAsset(const std::string& path);
        static std::filesystem::path ResolvePath(const std::string& path);
        static double GetDuration(const PlayableDirectorComponent& director);

        // The entity a track is bound to (the director entity if there is no binding)
        static Entity ResolveBinding(Scene& scene, Entity director, size_t trackIndex);

        static void ForgetScene(Scene* scene);
        static void Shutdown();
    };
}
