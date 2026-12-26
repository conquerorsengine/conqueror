#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// The Unity Splines package: Spline Container (the curve), Spline Animate (motion along the path),
// Spline Extrude (a tube mesh), Spline Instantiate (laying out copies along the path).
namespace Conqueror
{
    class Scene;
    class Entity;

    enum class SplineTangentMode : int { CatmullRom = 0, Linear };

    struct SplineContainerComponent
    {
        std::vector<glm::vec3> Knots{ { -3.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -2.0f }, { 3.0f, 0.0f, 0.0f } }; // in local space
        bool Closed = false;
        SplineTangentMode Mode = SplineTangentMode::CatmullRom;
        bool ShowGizmo = true;           // draw even while not selected
    };

    enum class SplineLoopMode : int { Once = 0, Loop, PingPong };

    struct SplineAnimateComponent
    {
        uint64_t Container = 0;          // the curve entity (0 = this entity)
        float Speed = 2.0f;              // m/s
        bool UseDuration = false;
        float Duration = 5.0f;           // s (while UseDuration is on)
        SplineLoopMode Loop = SplineLoopMode::Loop;
        bool AlignToPath = true;
        bool PlayOnAwake = true;
        float StartOffset = 0.0f;        // 0..1
        // Runtime (not serialised)
        float NormalizedTime = 0.0f;
        bool Playing = false;
        bool Started = false;
        int Direction = 1;
    };

    // Tube: a round tube; Profile: your own cross section (road, kerb, barrier, rail) extruded along the curve in
    // a horizontal frame (relative to the world up) — the road does not bank and twist while the curve turns
    enum class SplineExtrudeShape : int { Tube = 0, Profile };

    struct SplineExtrudeComponent
    {
        uint64_t Container = 0;          // 0 = this entity
        SplineExtrudeShape Shape = SplineExtrudeShape::Tube;
        float Radius = 0.25f;
        int Sides = 12;
        float SegmentsPerUnit = 4.0f;
        bool Capped = true;
        float RangeStart = 0.0f;         // 0..1: start (splitting into pieces: each piece produces its own range)
        float Range = 1.0f;              // 0..1: how much of the curve (a growing road); end
        // Profile: the cross-section points (x = right, y = up in metres, z = the texture coordinate along the cross
        // section). Consecutive points form a face (a hard edge); the visible face is on the left of the travel
        // direction: for a road facing up order them left to right, for solid shapes clockwise. Two consecutive points
        // at the same position only change the texture coordinate.
        std::vector<glm::vec3> Profile{ { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 1.0f } };
        float UVLength = 4.0f;           // every how many metres along the curve the texture repeats (rounded to an integer on a closed curve)
        bool SwapUV = false;             // u = along the curve, v = the cross section (horizontal textures like barrier signs)
        // Runtime
        uint64_t BuiltHash = 0;
    };

    // Spline Mesh (Unreal Spline Mesh Component): a mesh bends along the curve. Source: the Source Model or the Mesh Renderer's
    // primitive mesh. With Tile off the mesh is stretched once over the curve's range; with it on it repeats at its own length (a
    // fence, a rail, a pipeline)
    enum class SplineMeshAxis : int { X = 0, Y, Z };

    struct SplineMeshComponent
    {
        uint64_t Container = 0;          // 0 = this entity
        std::string SourceModel;         // .glb / .gltf / .fbx / .obj (the Mesh Renderer's primitive if empty)
        SplineMeshAxis ForwardAxis = SplineMeshAxis::Z;
        float RangeStart = 0.0f;
        float Range = 1.0f;
        bool Tile = false;
        glm::vec2 Scale{ 1.0f, 1.0f };   // cross-section scale (right, up)
        // Runtime
        uint64_t BuiltHash = 0;
    };

    struct SplineInstantiateComponent
    {
        uint64_t Container = 0;          // 0 = this entity
        std::string Prefab;              // .cqprefab (Template is copied if empty)
        uint64_t Template = 0;           // the entity to copy
        float Spacing = 1.0f;            // m
        bool AlignToPath = true;
        glm::vec3 PositionOffset{ 0.0f };
        // Runtime
        bool Spawned = false;
    };

    namespace Splines
    {
        // A curve point in local space; t 0..1 by arc length (constant speed)
        CQ_API glm::vec3 EvaluateLocal(const SplineContainerComponent& spline, float t, glm::vec3* tangent = nullptr);
        CQ_API float LocalLength(const SplineContainerComponent& spline);
        // World space (with the entity's transform)
        CQ_API bool EvaluateWorld(Scene& scene, uint32_t containerEntity, float t, glm::vec3& position, glm::vec3* tangent = nullptr);
        CQ_API float WorldLength(Scene& scene, uint32_t containerEntity);
        // The t nearest to a world point
        CQ_API float NearestT(Scene& scene, uint32_t containerEntity, const glm::vec3& point);

        // Animate / Extrude / Instantiate (Extrude is previewed in the editor)
        CQ_API void Update(Scene& scene, float dt, bool runtime);
        // Gizmo for the selected entities (curve, knots)
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity, bool selected);
        CQ_API void ResetRuntime(Scene& scene);
    }

    void RegisterSplineComponents();
}
