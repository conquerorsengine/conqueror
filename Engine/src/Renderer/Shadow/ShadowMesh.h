#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace Conqueror
{
    class Mesh;
    class VertexArray;

    // The geometry of a mesh for a shadow map: positions only (corners that differ in the normal or the texture place are one), the triangles grouped by the
    // direction they face. A light needs only the groups that can face it: the others are not sent at all, a third of a car's triangles. Which triangle is
    // drawn first does not matter to a depth map, so the shadow map is the same
    class CQ_API ShadowMesh
    {
    public:
        static constexpr int kGroups = 96;   // 4 x 4 on every face of a cube
        // Which of a mesh's groups a light can reach (by their number among the mesh's groups with triangles)
        struct Facing
        {
            uint8_t On[kGroups] = {};
            void Add(const Facing& other) { for (int i = 0; i < kGroups; ++i) On[i] |= other.On[i]; }
        };

        struct Geometry
        {
            std::vector<glm::vec3> Positions;
            std::vector<uint32_t> Indices;
            struct Group { glm::vec3 Axis{ 0.0f }; float Spread = 1.0f; uint32_t First = 0, Count = 0; };   // Spread: the sine of the widest angle to the axis (1: any)
            Group Groups[kGroups];
        };
        // Any thread
        static Geometry Build(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices);

        // The shadow geometry of a mesh, or null: a small one, one whose vertices change, or not made yet (it is made on another thread, one upload a frame)
        static const ShadowMesh* Find(const Mesh& mesh);
        // At the start of a frame's shadows: takes over what is finished
        static void Update();
        static void Shutdown();

        // The groups a light can reach. towardLight: world space; mirrored objects count too. The answer for the last few directions is kept: the cascades ask
        // for the same object one after the other, and most objects stand still
        const Facing& FacingLight(const glm::mat4& world, const glm::vec3& towardLight) const { return PartFor(world, towardLight).On; }
        bool HasGroups() const;   // false: too small, always drawn as a whole
        uint32_t CountTriangles(const Facing& facing) const;
        // One object, only the groups the light can reach / everything (instances 0: a plain draw) / the given groups. The vertex array is bound.
        // known: the caller keeps it from one cascade to the next, for the same object and light (saves the search)
        struct Part;
        struct Known { const Part* Of = nullptr; uint64_t Made = 0; };
        void DrawFacing(const glm::mat4& world, const glm::vec3& towardLight, Known* known = nullptr) const;
        // The same for several meshes under one matrix (the parts of a model): one call for all that share a vertex array. Add, then Flush before the matrix changes
        struct Batch
        {
            const VertexArray* Array = nullptr;
            std::vector<int32_t> Counts;
            std::vector<const void*> Offsets;
            void Flush();
        };
        void AddFacing(Batch& batch, const glm::mat4& world, const glm::vec3& towardLight, Known* known) const;
        void DrawAll(uint32_t instances = 0) const;
        void Draw(const Facing& facing, uint32_t instances) const;
        const std::shared_ptr<VertexArray>& GetVertexArray() const { return m_VertexArray; }
        uint32_t GetTriangleCount() const { return m_Triangles; }

        // Some of the groups as pieces of the index buffer
        struct Part
        {
            uint64_t Made = 0;   // another number for every direction that takes this place
            Facing On;
            int Runs = -1;
            int32_t Counts[kGroups];
            const void* Offsets[kGroups];
        };

    private:
        const Part& PartFor(const glm::mat4& world, const glm::vec3& towardLight, Known* known) const;
        const Part& PartFor(const glm::mat4& world, const glm::vec3& towardLight) const;
        void MakeRuns(Part& part) const;
        void SetGroups(const Geometry::Group* groups, uint32_t triangles);

        std::shared_ptr<VertexArray> m_VertexArray;   // (small meshes share one)
        uint32_t m_FirstCorner = 0, m_FirstIndex = 0;   // its place in the vertex array
        // The groups that have triangles, in the order of the index buffer
        int m_Used = 0;
        uint32_t m_First[kGroups], m_Count[kGroups];
        float m_AxisX[kGroups] = {}, m_AxisY[kGroups] = {}, m_AxisZ[kGroups] = {}, m_Least[kGroups] = {};   // a group is drawn if its axis . the light's direction is above Least
        uint32_t m_Triangles = 0;
        static constexpr size_t kParts = 8;
        struct Direction { glm::mat3 Turn{ 0.0f }; glm::vec3 Light{ 0.0f }; };   // the object's rotation and size, and the light, a part was made for
        mutable std::vector<Direction> m_Directions;   // (apart from the parts, which are large: all of them are looked at in every search)
        mutable std::vector<Part> m_Parts;
        mutable size_t m_NextPart = 0, m_LastPart = 0;   // the one to replace next; the one asked for last (the next cascade asks in the same order)
    };
}
