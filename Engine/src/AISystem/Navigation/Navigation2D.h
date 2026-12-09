#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// 2D navigation (Godot NavigationRegion2D / NavigationAgent2D / NavigationObstacle2D / NavigationLink2D): walkable regions on the
// XY plane (an outline polygon) are rasterised into a cell grid; the static 2D colliders inside the region (box, circle, capsule,
// polygon, solid tiles) and Carve obstacles are inflated by the agent radius and subtracted. Overlapping / adjacent regions merge.
// Pathfinding is 8-neighbour A* (without cutting corners, with links) + reduction to corner points with line of sight. Agents
// follow the path and avoid each other and the avoidance obstacles; if they cannot reach the target they go to the nearest point
namespace Conqueror
{
    class Scene;

    struct NavigationRegion2DComponent
    {
        std::vector<glm::vec2> Outline{ { -5.0f, -5.0f }, { 5.0f, -5.0f }, { 5.0f, 5.0f }, { -5.0f, 5.0f } };   // local, the walkable area
        float CellSize = 0.1f;          // grid resolution (units)
        float AgentRadius = 0.25f;      // stays this far away from the edges and obstacles
        bool ParseColliders = true;     // the static 2D colliders and solid tiles inside the region are obstacles
        float TravelCost = 1.0f;        // the cost multiplier of walking in this region
        bool Enabled = true;
        // Read-only
        int WalkableCells = 0;
        bool Baked = false;
    };

    struct NavigationAgent2DComponent
    {
        glm::vec2 TargetPosition{ 0.0f };
        bool HasTarget = false;               // true when TargetPosition is set (Inspector / script)
        float MaxSpeed = 3.0f;                // units / second
        float PathDesiredDistance = 0.15f;    // moves on to the next path point when this close to one
        float TargetDesiredDistance = 0.15f;  // finishes when this close to the target
        float Radius = 0.25f;                 // avoidance radius
        bool AvoidanceEnabled = true;
        bool AutoMove = true;                 // moves the object itself (with the Character Body 2D / Rigidbody 2D if present)
        float RepathInterval = 0.25f;         // if the target moves, the path is refreshed at this interval (seconds)
        // Read-only
        bool Finished = true;
        bool Reachable = true;
        glm::vec2 NextPathPosition{ 0.0f };
        glm::vec2 Velocity{ 0.0f };
        float PathLength = 0.0f;
        // Runtime
        std::vector<glm::vec2> Path;
        int PathIndex = 0;
        glm::vec2 PathTarget{ 1e30f };
        float RepathTimer = 0.0f;
    };

    struct NavigationObstacle2DComponent
    {
        float Radius = 0.5f;                  // a circle obstacle (if Size is zero)
        glm::vec2 Size{ 0.0f };               // a box obstacle (local, full size)
        bool CarveNavigation = true;          // carves the navigation area (updated when it moves)
        bool AvoidanceEnabled = true;         // agents avoid it
    };

    struct NavigationLink2DComponent
    {
        glm::vec2 StartPosition{ -1.0f, 0.0f };   // local
        glm::vec2 EndPosition{ 1.0f, 0.0f };
        bool Bidirectional = true;
        float TravelCost = 1.0f;
        bool Enabled = true;
    };

    namespace Navigation2D
    {
        // (Re)rasterise the regions into the grid; called by itself at Play start and on changes
        CQ_API void Bake(Scene& scene);
        CQ_API bool IsBaked(Scene& scene);
        // Path: corner points (the start included); if the target cannot be reached, to the nearest point, complete =
        // false. false if there is no path
        CQ_API bool FindPath(Scene& scene, const glm::vec2& start, const glm::vec2& end, std::vector<glm::vec2>& outPath, bool* complete = nullptr);
        CQ_API bool IsWalkable(Scene& scene, const glm::vec2& point);
        // The nearest walkable point (within maxDistance)
        CQ_API bool ClosestPoint(Scene& scene, const glm::vec2& point, glm::vec2& out, float maxDistance = 5.0f);
        // Agents (every frame in the game)
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void OnRuntimeStart(Scene& scene);
        CQ_API void ForgetScene(Scene* scene);
        CQ_API bool SetTarget(Scene& scene, uint32_t entity, const glm::vec2& target);
        // Editor: the walkable area of the selected regions, the links and the agent paths
        CQ_API void DrawEditorGizmos(Scene& scene, const std::vector<uint32_t>& selection);
    }

    void RegisterNavigation2DComponents();
}
