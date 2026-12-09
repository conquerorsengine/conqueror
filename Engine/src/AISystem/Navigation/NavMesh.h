#pragma once

#include "Core/Base/Base.h"
#include "AISystem/Components/NavComponents.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <vector>

// Navigation mesh (like Recast): the scene geometry is rasterised into a voxel height field; walkable
// "floor cells" are extracted by slope, step, ceiling clearance and agent radius (multi-storey structures
// included). Pathfinding is A* on the cell graph (area costs, NavMesh Link connections) + line-of-sight
// smoothing.
namespace Conqueror
{
    class Scene;

    enum NavAreaId : uint8_t { NavArea_Walkable = 0, NavArea_NotWalkable = 1, NavArea_Jump = 2 };
    constexpr int kNavMaxAreas = 32;

    struct NavBuildSettings
    {
        float CellSize = 0.166f;
        float CellHeight = 0.1f;
        float AgentRadius = 0.5f;
        float AgentHeight = 2.0f;
        float MaxSlope = 45.0f;
        float StepHeight = 0.4f;
    };

    // Compatibility: the data structure of the old triangle-based mesh (debugging / export)
    struct NavTriangle
    {
        glm::vec3 Vertices[3]{};
        glm::vec3 Normal{};
        glm::vec3 Center{};
        int Neighbors[3] = { -1, -1, -1 };
        float Area{};
        int AreaType = 0;
    };

    class CQ_API NavMesh
    {
    public:
        struct Cell
        {
            float Y = 0.0f;                 // floor height
            float Clearance = 0.0f;         // clearance above
            uint8_t Area = NavArea_Walkable;
            int32_t Neighbors[4] = { -1, -1, -1, -1 };   // +x, +z, -x, -z
            int32_t Column = 0;
        };

        struct Link
        {
            glm::vec3 Start{ 0.0f }, End{ 0.0f };
            int StartCell = -1, EndCell = -1;
            bool Bidirectional = true;
            float Cost = 1.0f;
            uint8_t Area = NavArea_Jump;
        };

        NavMesh();

        // ---- Sorgular
        bool IsBaked() const { return !m_Cells.empty(); }
        int FindNearestCell(const glm::vec3& position, float maxDistance = 3.0f) const;
        bool SamplePosition(const glm::vec3& position, float maxDistance, glm::vec3& outPosition) const;
        // Path: the start and the target are snapped to the nearest points on the mesh; if the target cannot be reached it
        // goes to the nearest point (complete=false)
        bool FindPath(const glm::vec3& start, const glm::vec3& end, std::vector<NavPathPoint>& outPath, uint32_t areaMask = 0xFFFFFFFFu,
                      bool* outComplete = nullptr) const;
        // A straight line on the mesh: false and the hit point if there is an obstacle / an edge
        bool Raycast(const glm::vec3& from, const glm::vec3& to, glm::vec3& outHit, uint32_t areaMask = 0xFFFFFFFFu) const;
        bool GetHeight(const glm::vec3& position, float& outY) const;
        glm::vec3 CellPosition(int cell) const;
        const Cell& GetCell(int i) const { return m_Cells[(size_t)i]; }
        size_t GetCellCount() const { return m_Cells.size(); }
        const std::vector<Link>& GetLinks() const { return m_Links; }
        const NavBuildSettings& GetSettings() const { return m_Settings; }

        // ---- Alan maliyetleri (Unity Navigation Areas)
        void SetAreaCost(int area, float cost) { if (area >= 0 && area < kNavMaxAreas) m_AreaCost[(size_t)area] = cost; }
        float GetAreaCost(int area) const { return area >= 0 && area < kNavMaxAreas ? m_AreaCost[(size_t)area] : 1.0f; }

        // ---- Dynamic obstacles (Carve): cell obstacle
        void ClearBlocked();
        void BlockBox(const glm::mat4& transform, const glm::vec3& center, const glm::vec3& size, float expand);
        bool IsBlocked(int cell) const { return !m_Blocked.empty() && m_Blocked[(size_t)cell] != 0; }
        uint64_t GetBlockedVersion() const { return m_BlockedVersion; }

        // ---- Bake result (NavMeshBuilder fills it)
        void Clear();
        void SetGrid(const glm::vec3& origin, int width, int depth, const NavBuildSettings& settings);
        int AddCell(int x, int z, const Cell& cell);
        void FinishColumns();
        std::vector<Cell>& MutableCells() { return m_Cells; }
        std::vector<Link>& MutableLinks() { return m_Links; }
        int ColumnStart(int x, int z) const;
        int ColumnCount(int x, int z) const;
        uint64_t GetVersion() const { return m_Version; }

        // ---- Old API (triangle list): cell quads for debugging
        void AddTriangle(const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2, int areaType = 0);
        void BuildConnectivity() {}
        const std::vector<NavTriangle>& GetTriangles() const { return m_LegacyTriangles; }
        int FindClosestTriangle(const glm::vec3& position) const;

        glm::vec3 GetOrigin() const { return m_Origin; }
        int GetWidth() const { return m_Width; }
        int GetDepth() const { return m_Depth; }

    private:
        bool LineOfSight(int fromCell, int toCell, uint32_t areaMask) const;
        int NeighborDiagonal(int cell, int dirA, int dirB) const;

        glm::vec3 m_Origin{ 0.0f };
        int m_Width = 0, m_Depth = 0;
        NavBuildSettings m_Settings;
        std::vector<Cell> m_Cells;
        std::vector<std::vector<int>> m_ColumnCells;   // during the bake
        std::vector<int32_t> m_ColumnStart;            // Width*Depth+1
        std::vector<Link> m_Links;
        std::vector<std::vector<int>> m_LinksFrom;      // cell -> link
        std::vector<uint8_t> m_Blocked;
        std::array<float, kNavMaxAreas> m_AreaCost{};
        uint64_t m_Version = 0, m_BlockedVersion = 0;
        std::vector<NavTriangle> m_LegacyTriangles;

        friend class NavMeshBuilder;
    };

    class CQ_API NavMeshBuilder
    {
    public:
        // Bakes the geometry the NavMesh Surfaces in the scene cover (Modifier / Modifier Volume / Link
        // included)
        static void Bake(Scene* scene, NavMesh& outNavMesh);
        // Did the scene geometry change since the last bake (the decision to rebake at game start)
        static uint64_t ComputeSceneSignature(Scene* scene);
    };
}
