#pragma once

#include "Core/Base/Base.h"
#include "Mesh.h"

#include <cstdint>
#include <vector>

// Mesh simplification (Garland-Heckbert quadric error metric, half-edge collapse). Positions stay the same as the
// source, vertex attributes (UV, normal) are copied; UV seams and open edges are protected with penalty planes,
// collapses that flip triangles or break the manifold are rejected. Used by Auto LOD and the cluster (Nanite)
// hierarchy.
namespace Conqueror::MeshSimplifier
{
    struct Options
    {
        float TargetRatio = 0.5f;      // share of triangles kept (0..1)
        uint32_t TargetTriangles = 0;  // if > 0, instead of the ratio
        float MaxError = 1e30f;        // upper limit of the error relative to the bounding box diagonal (e.g. 0.01)
        bool LockBorders = false;      // open edge vertices never move (for seamless LOD between clusters)
        float SeamWeight = 1.0f;       // weight for protecting UV / normal seams
    };

    struct Result
    {
        std::vector<Vertex> Vertices;
        std::vector<uint32_t> Indices;
        float Error = 0.0f;            // the largest relative error reached
    };

    CQ_API Result Simplify(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices, const Options& options = {});
}
