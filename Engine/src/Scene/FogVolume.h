#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// Fog Volume (Godot FogVolume, Unreal Local Fog Volume): adds local density to the volumetric fog (Lighting > Post > Volumetric Fog)
// - a box, ellipsoid, cylinder, cone or everywhere. A negative density carves the fog (a cave entrance, inside a house). Edge
// softening, thinning with height, its own colour (albedo) and emission (self-lit fog). Has no effect while volumetric fog is off
// (as in Godot); with the global density set to 0 only the volumes show
namespace Conqueror
{
    class Scene;

    enum class FogVolumeShape : int { Box = 0, Ellipsoid, Cylinder, Cone, World };

    struct FogVolumeComponent
    {
        FogVolumeShape Shape = FogVolumeShape::Box;
        glm::vec3 Size{ 4.0f, 2.0f, 4.0f };      // local full size (multiplied by the scale)
        float Density = 0.2f;                    // per unit (negative: carves the fog)
        glm::vec3 Albedo{ 1.0f };
        glm::vec3 Emission{ 0.0f };              // self-emitted light (proportional to the density)
        float HeightFalloff = 0.0f;              // thinning upward from the volume's base
        float EdgeFade = 0.1f;                   // the soft transition margin at the edges (0..1)
    };

    namespace FogVolumes
    {
        constexpr int MaxVolumes = 32;

        // Shader layout: the transform to local space (world -> unit volume), the parameters
        struct GPUVolume
        {
            glm::mat4 WorldToUnit;               // point -> [-1, 1] cube
            glm::vec4 Params;                    // x shape, y density, z height thinning (unit space), w edge
            glm::vec4 Albedo;
            glm::vec4 Emission;
        };

        // The view's (Scene::RenderScene3D) active volumes; the volumetric fog pass reads them
        CQ_API void Collect(Scene& scene);
        CQ_API const std::vector<GPUVolume>& GetFrameVolumes();
    }

    void RegisterFogVolumeComponents();
}
