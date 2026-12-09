#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>

// Ray Traced GI (dynamic global illumination like Unreal Lumen, the DDGI method): light probes sitting on a world grid around
// the camera trace rays every frame (a part of them, with a ray budget) into the scene's two-level BVH (RayTracingScene). The
// direct light of the surface a ray hits (sun, point, spot, area; with shadow rays), its emission and the indirect light from
// the previous frame's probes (infinite bounces), and the sky light of the rays that miss are gathered into the probes. The
// probes keep the irradiance and the surface distance (visibility: no light leaks from behind walls) in octahedral atlases; they
// are blended over time, probes in enclosed spots are pushed out, those stuck inside geometry are turned off. Forward lighting
// (Lighting.glsl) samples the probes instead of the ambient light: indoors goes dark, surfaces hit by the sun light up their
// surroundings and carry their colour, emissive surfaces give light. No baking: when the lights, objects and sky change it
// updates within a few frames. The volume slides with the camera cell by cell (an unbounded world).
namespace Conqueror
{
    class Scene;
    struct RenderCamera;
    struct PostProcessSettings;

    namespace RayTracedGI
    {
        struct Stats
        {
            bool Active = false;
            glm::ivec3 Counts{ 0 };
            int Probes = 0;
            int ProbesUpdated = 0;           // this frame
            int RaysTraced = 0;              // this frame
            int InactiveProbes = 0;          // the last measure (inside geometry)
            float Spacing = 0.0f;
            int Triangles = 0;
            int Instances = 0;
            int PendingBuilds = 0;
        };

        // Before the view's opaque draw (after the lights are given to Renderer3D): the probes are updated and bound to Renderer3D.
        // If off (or with an orthographic camera) the binding is removed. view: views drawn in the same frame (editor / game) have
        // separate volumes. trace false: no rays are traced, the view's existing volume is bound (secondary cameras)
        CQ_API void Update(Scene& scene, const RenderCamera& camera, const PostProcessSettings& settings, uint32_t view, bool trace = true);
        // The view is done: so other draws (previews, thumbnails) are not affected by the probes
        CQ_API void EndView();
        // The view's volume is rebuilt from scratch on the next frame (teleport, scene change)
        CQ_API void Reset();
        CQ_API const Stats& GetStats();
        // Debugging: the irradiance a point gets from the probes (not computed on the CPU side; the last probe data for tests /
        // display)
        CQ_API bool ReadProbe(uint32_t view, const glm::ivec3& cell, glm::vec3& irradianceUp, int& state);
    }
}
