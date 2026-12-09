#pragma once

#include "Core/Base/Base.h"
#include "Mesh.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

// Virtual geometry (like Unreal Nanite, CPU culled): the mesh is split into clusters of ~128 triangles;
// neighbouring clusters are grouped and simplified with locked borders (MeshSimplifier, LockBorders) to produce the
// upper-level clusters, forming a cluster DAG. Every frame the screen-space error is computed for every cluster;
// the clusters whose error is below the threshold but whose parent group's error is above it are drawn (crack-free
// continuous LOD). Clusters outside the view are culled, the selected ones are drawn with a single
// glMultiDrawElements.
namespace Conqueror
{
    class VertexArray;

    struct ClusterInfo
    {
        uint32_t IndexOffset = 0;         // in the merged index buffer (index count)
        uint32_t IndexCount = 0;
        glm::vec3 Center{ 0.0f };         // visibility culling sphere
        float Radius = 0.0f;
        glm::vec3 LodCenter{ 0.0f };      // the sphere its own error is measured on (the group it was formed in)
        float LodRadius = 0.0f;
        float Error = 0.0f;               // object space (leaf = 0)
        glm::vec3 ParentLodCenter{ 0.0f };
        float ParentLodRadius = 0.0f;
        float ParentError = 1e30f;        // the error of the group it belongs to (root = infinity)
        int Level = 0;
    };

    class CQ_API ClusterMesh
    {
    public:
        // Build (expensive; may be called on a background thread): creates no GPU buffers
        static std::shared_ptr<ClusterMesh> Build(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices,
                                                  uint32_t clusterSize = 128);
        // Set up the GPU buffers (main thread)
        void Upload();
        bool IsUploaded() const { return (bool)m_VertexArray; }

        // Selection: the camera position in object space, the world scale, the projection scale (P[1][1] * screen height / 2)
        // and the pixel threshold. frustum: world-space planes (point·xyz + w >= -r is visible); world: the object's world
        // matrix
        void Select(const glm::vec3& cameraLocal, float worldScale, float pixelScale, float thresholdPixels, bool orthographic,
                    const glm::mat4& world, const glm::vec4* frustum, std::vector<uint32_t>& outClusters) const;
        // Draw the selected clusters (with the bound shader); the number of triangles drawn
        uint32_t Draw(const std::vector<uint32_t>& clusters) const;

        const std::vector<ClusterInfo>& GetClusters() const { return m_Clusters; }
        uint32_t GetLeafTriangleCount() const { return m_LeafTriangles; }
        int GetLevelCount() const { return m_Levels; }
        const std::shared_ptr<VertexArray>& GetVertexArray() const { return m_VertexArray; }

    private:
        std::vector<Vertex> m_Vertices;
        std::vector<uint32_t> m_Indices;
        std::vector<ClusterInfo> m_Clusters;
        uint32_t m_LeafTriangles = 0;
        int m_Levels = 0;
        std::shared_ptr<VertexArray> m_VertexArray;
    };
}
