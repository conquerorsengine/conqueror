#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>

// NavMesh Agent movement (Unity NavMeshAgent): path following, acceleration / braking, angular speed,
// snapping to the ground, NavMesh Link traversal (a jump arc), avoidance between agents, Carve
// obstacles and path recomputation.
namespace Conqueror
{
    class Scene;
    class NavMesh;

    namespace NavAgents
    {
        // At game start: bake if the NavMesh Surface is "Bake On Play" (if the scene changed); from the cache
        // for the same scene
        CQ_API void OnRuntimeStart(Scene& scene);
        // The editor's "Bake" button / script: bake and cache
        CQ_API void Bake(Scene& scene);
        // If the scene geometry has not changed since the last bake, the cached mesh is used, otherwise it bakes (NavBake from a
        // script: no ~60 ms rebake on every Play)
        CQ_API void BakeCached(Scene& scene);
        // When a scene is opened / saved in the editor: the "Bake On Play" mesh is baked into the cache in advance (the scene's own
        // mesh is not touched); no bake hitch on the first Play (same geometry)
        CQ_API void Prebake(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        CQ_API bool SetDestination(Scene& scene, uint32_t agent, const glm::vec3& destination);
        CQ_API void Warp(Scene& scene, uint32_t agent, const glm::vec3& position);
        CQ_API void Stop(Scene& scene, uint32_t agent, bool stopped);
        // Editor: draw the baked mesh (cells) semi-transparent
        CQ_API void DrawDebug(const NavMesh& nav, const glm::mat4& viewProjection);
        // Deferred to be drawn after post-processing in a view with temporal anti-aliasing (like DebugDraw::Defer): going into TAA with the
        // scene, it stayed in the history and left a ghost when the navigation view was turned off. The caller copies the scene depth into
        // the output buffer and calls RenderDeferredDebug
        CQ_API void DeferDebug(const NavMesh& nav, const glm::mat4& viewProjection);
        CQ_API bool HasDeferredDebug();
        CQ_API void RenderDeferredDebug();
        CQ_API void Shutdown();
    }
}
