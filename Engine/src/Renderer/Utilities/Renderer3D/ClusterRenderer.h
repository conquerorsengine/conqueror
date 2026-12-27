#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>

// GPU-driven virtual geometry like Nanite (the Virtual Geometry component): the clusters are selected on the GPU, not the CPU — LOD
// by screen-space error (a crack-free cut of the cluster DAG), view frustum and occlusion with the HZB. All objects using the same
// cluster mesh and material in a single indirect multi-draw (glMultiDrawElementsIndirectCount): with thousands of objects the CPU
// cost is one matrix per object. Two-pass occlusion (Nanite): pass 1 draws the clusters visible in the previous frame; when the
// opaque draw ends, an HZB (a farthest-depth pyramid) is built from the depth, and pass 2 draws the ones that are now visible from
// the remaining clusters (spots uncovered when the camera turns fill in the same frame, no lag or holes); the visibility carries over
// to the next frame. The shadow cascades use the same selection with the cascade's light volume and a coarser threshold. On an
// unsupported driver (no GL 4.6 / ARB_indirect_parameters) the old CPU selection is used.
namespace Conqueror
{
    class Scene;
    struct RenderCamera;

    namespace ClusterRenderer
    {
        struct Stats
        {
            int Instances = 0;               // the number of objects (submeshes) on the GPU path this frame
            int Batches = 0;                 // indirect draw batches
            uint32_t ClustersDrawn = 0;      // (from a few frames earlier) clusters drawn, pass 1 + pass 2
            uint32_t TrianglesDrawn = 0;
            uint32_t ClustersOccluded = 0;   // selected by the frustum and LOD but occluded (not drawn)
        };

        CQ_API bool Supported();
        // This frame's objects with Virtual Geometry (before the shadows): drawable, whether the object is drawn in this view (LOD group,
        // occlusion culling ...). Objects that are not ready (their clusters are being built in the background) are drawn the old way
        // view: views drawn in the same frame (editor, game, captures) keep their own visibility bits
        CQ_API void Gather(Scene& scene, const RenderCamera& camera, uint32_t view, const std::function<bool(uint32_t)>& drawable);
        // Is the object on the GPU path this frame (the models and the shadow loop skip it)
        CQ_API bool Handles(uint32_t entity);
        // Does DrawShadows draw anything this frame
        CQ_API bool CastsShadows();
        // Shadow cascade: the light volume planes; rebinds the (instanced) depth shader before drawing
        CQ_API void DrawShadows(const glm::vec4* planes, const std::function<void()>& bindDepthShader);
        // Main view, pass 1 (those visible in the previous frame)
        CQ_API void DrawOpaque(const RenderCamera& camera);
        // The opaque draw is done: HZB + pass 2 (those now visible) and the visibility update
        CQ_API void DrawDisoccluded(const RenderCamera& camera);
        // The end of this view (the next RenderScene3D gathers again)
        CQ_API void EndView();
        CQ_API const Stats& GetStats();
        // Culling with occlusion (r.Nanite.Occlusion): when off, all clusters fitting the view + LOD are
        // drawn every frame
        CQ_API void SetOcclusionCulling(bool on);
        CQ_API bool GetOcclusionCulling();
        // r.Nanite: when off, the old CPU selection (comparison / troubleshooting)
        CQ_API void SetEnabled(bool on);
        CQ_API bool GetEnabled();
    }
}
