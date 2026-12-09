#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <memory>

// Virtual Geometry (like Unreal Nanite): the model's static meshes are turned into a cluster DAG (in the background),
// then every frame the clusters are chosen by screen-space error and drawn - full detail up close, a few clusters far
// away, without cracks. The clusters belong to the mesh asset (all objects using the same model share them). The
// shadow pass uses a coarser threshold.
namespace Conqueror
{
    class Scene;
    class Mesh;
    class ClusterMesh;

    struct VirtualGeometryComponent
    {
        bool Enabled = true;
        float ErrorThreshold = 1.0f;      // pixels: the detailed clusters if the cluster simplification error on screen is larger than this
        float ShadowErrorThreshold = 4.0f;
        int ClusterSize = 128;            // triangles per cluster
        bool VisualizeClusters = false;   // each cluster in a different colour

        // Info (runtime)
        bool Ready = false;
        int Clusters = 0;
        int Levels = 0;
        int TrianglesTotal = 0;
        int TrianglesDrawn = 0;
        int ClustersDrawn = 0;
    };

    namespace VirtualGeometry
    {
        // The cluster mesh if ready (otherwise starts building it in the background and returns
        // nullptr)
        CQ_API std::shared_ptr<ClusterMesh> Acquire(const std::shared_ptr<Mesh>& mesh, int clusterSize, bool wait = false);
        // Upload finished builds to the GPU (every frame on the main thread)
        CQ_API void Update();
        CQ_API void ClearCache();
    }

    void RegisterVirtualGeometryComponents();
}
