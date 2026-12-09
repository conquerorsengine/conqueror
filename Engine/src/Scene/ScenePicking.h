#pragma once

#include "Core/Base/Base.h"
#include "Entity.h"

#include <glm/glm.hpp>
#include <vector>

namespace Conqueror
{
    class Scene;

    struct PickResult
    {
        Entity Hit;
        float Distance = 0.0f;
        glm::vec3 Point{ 0.0f };
        glm::vec3 Normal{ 0.0f, 1.0f, 0.0f };   // RaycastSurface: the normal of the surface hit (facing the ray)
    };

    // A ray test against the visual bounds (editor selection, focusing, in-game mouse queries). For
    // meshes / models the real vertex bounds (cached), for sprites the texture size, for objects
    // without geometry (lights, cameras, sounds) a small pick sphere is used.
    class CQ_API ScenePicking
    {
    public:
        static bool Raycast(Scene& scene, const glm::vec3& origin, const glm::vec3& direction, PickResult& out,
                            bool includeIconOnlyEntities = true);
        // A surface ray test (dragging from the Create menu into the Viewport and placing, like Unreal's Place Actors): at triangle
        // level for meshes and models, against the height field for terrain, in its own plane for sprites; objects without a
        // surface like lights / cameras / sounds do not count. ignore: entities that do not count (so the dragged preview object
        // does not climb onto itself)
        static bool RaycastSurface(Scene& scene, const glm::vec3& origin, const glm::vec3& direction, PickResult& out,
                                   const std::vector<uint32_t>& ignore = {});
        // The entity's bounds in local space (false if none)
        static bool GetLocalBounds(Entity entity, glm::vec3& outMin, glm::vec3& outMax);
        // Bounds in world space (the transformed AABB)
        static bool GetWorldBounds(Entity entity, glm::vec3& outMin, glm::vec3& outMax);
    };
}
