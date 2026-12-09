#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <unordered_set>

namespace Conqueror
{
    class Scene;
    struct RenderCamera;

    // Component-based gameplay systems: Rotator, Projectile Movement, constraints (Look At / Aim /
    // Position / Rotation / Scale / Parent), Camera Follow, Trail records, wind zones and LOD groups.
    namespace GameplaySystems
    {
        // runtime=false: only the ones that run in the editor too (constraints, RunInEditor
        // rotators)
        CQ_API void Update(Scene& scene, float dt, bool runtime);
        // End of frame (after the scripts' LateUpdate): camera follow
        CQ_API void LateUpdate(Scene& scene, float dt, bool runtime);
        // Transparent pass: Line Renderer + Trail Renderer
        CQ_API void RenderRibbons(Scene& scene);
        // LOD selection by the camera; the entities to hide are written into the 'hidden' set
        CQ_API void UpdateLOD(Scene& scene, const RenderCamera& camera, std::unordered_set<uint32_t>& hidden);
        // The wind of the active wind zones at this point (acceleration, m/s²)
        CQ_API bool HasWind();
        CQ_API glm::vec3 SampleWind(const glm::vec3& position);
        // The main wind of the Wind Zones at a point (direction * strength, with pulses) and the turbulence strength (the tree wind
        // is in the vertex shader)
        CQ_API void SampleWindParts(const glm::vec3& position, glm::vec3& main, float& turbulence);
        // Particle System Force Field: updates the velocity of a particle at a world position
        CQ_API bool HasForceFields();
        CQ_API void ApplyForceFields(const glm::vec3& position, glm::vec3& velocity, float dt);
        // Drop the runtime state when Play mode ends (trails, projectiles)
        CQ_API void ResetRuntime(Scene& scene);
        CQ_API void ForgetScene(Scene* scene);
    }
}
