#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <vector>

// Light Probe Group (Unity): hand-placed light probes. Generate Lighting bakes the indirect light (L2 spherical harmonics) at every
// probe's position; moving objects take their ambient light from the nearest probes (the same sampling path as the Adaptive Probe Volume
// probes). The baked probes are saved in the scene file and used in the game without rebaking.
namespace Conqueror
{
    class Scene;

    struct LightProbeGroupComponent
    {
        // Local positions (the default as in Unity: the 8 corners of a 1 m cube)
        std::vector<glm::vec3> Probes = {
            { -0.5f, -0.5f, -0.5f }, { 0.5f, -0.5f, -0.5f }, { -0.5f, 0.5f, -0.5f }, { 0.5f, 0.5f, -0.5f },
            { -0.5f, -0.5f, 0.5f }, { 0.5f, -0.5f, 0.5f }, { -0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f } };
    };

    namespace LightProbeGroups
    {
        // World positions of all probes of the enabled Light Probe Groups
        CQ_API void CollectWorldProbes(Scene& scene, std::vector<glm::vec3>& out);
        CQ_API bool Any(Scene& scene);
        // While selected, the probes (yellow spheres) and their neighbour links in the scene view
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
    }

    void RegisterLightProbeGroupComponents();
}
