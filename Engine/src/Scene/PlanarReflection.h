#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>

// Planar Reflection (Unreal): a mirror in the plane perpendicular to this object's up (+Y). Every frame the scene is drawn into a
// separate texture from a camera mirrored across the plane; surfaces close to the plane and facing it (floor, puddle, mirror)
// sample the reflection from the screen.
namespace Conqueror
{
    class Scene;
    struct RenderCamera;

    struct PlanarReflectionComponent
    {
        float ScreenPercentage = 50.0f;       // resolution of the reflection texture (percentage of the view)
        float DistanceFromPlaneFadeEnd = 1.0f;   // m: surfaces farther than this from the plane get no reflection
        float NormalDistortionStrength = 0.03f;
        float MaxRoughness = 0.6f;            // rougher surfaces stay with the sky reflection
        // Bilgi
        int Renders = 0;
    };

    namespace PlanarReflections
    {
        // Before the main view: draw from the mirrored camera for the nearest active plane (draw = the scene's drawing
        // function)
        CQ_API bool BuildMirroredCamera(const RenderCamera& camera, const glm::vec3& planePoint, const glm::vec3& planeNormal,
                                        RenderCamera& out);
    }

    void RegisterPlanarReflectionComponents();
}
