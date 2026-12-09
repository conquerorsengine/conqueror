#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Unreal Level Streaming / World Partition (simple): another scene file's objects are loaded "in addition" into the
// active scene (the environment / lighting settings are not loaded, the persistent level's stay in effect) and gathered
// under a "[Level] Name" root; unloading deletes that root. Level Streaming Volume: the level loads when the player
// enters the volume and unloads (with a delay) when they leave.
namespace Conqueror
{
    class Scene;
    class Entity;

    // On the root entity of an additively loaded level
    struct StreamedLevelComponent
    {
        std::string Source;              // project-relative .cqscene path
        std::string LevelName;
    };

    struct LevelStreamingVolumeComponent
    {
        std::string Level;               // .cqscene
        glm::vec3 Size{ 20.0f, 10.0f, 20.0f };   // box (multiplied by the entity's scale)
        std::string ActivatorTag = "Player";      // empty = the main camera
        bool UnloadWhenOutside = true;
        float UnloadDelay = 1.0f;
        glm::vec3 Offset{ 0.0f };        // world offset of the loaded level

        // Runtime
        bool Inside = false;
        bool Loaded = false;
        float OutsideTimer = 0.0f;
    };

    namespace LevelStreaming
    {
        // Load the level additively (returns the existing root if already loaded); the root entity or
        // NullEntity
        CQ_API uint32_t LoadAdditive(Scene& scene, const std::string& path, const glm::vec3& offset = glm::vec3(0.0f));
        CQ_API bool Unload(Scene& scene, const std::string& nameOrPath);
        CQ_API bool IsLoaded(Scene& scene, const std::string& nameOrPath);
        CQ_API std::vector<std::string> GetLoaded(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void ClearCache();
    }

    void RegisterLevelStreamingComponents();
}
