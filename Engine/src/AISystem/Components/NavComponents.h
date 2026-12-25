#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace Conqueror
{
    // A point on the path: if LinkIndex >= 0 this point is reached through a NavMesh Link (jump /
    // climb)
    struct NavPathPoint
    {
        glm::vec3 Position{ 0.0f };
        int LinkIndex = -1;
    };

    struct NavMeshAgentComponent
    {
        float Speed = 3.5f;
        float AngularSpeed = 120.0f;       // degrees / s
        float Acceleration = 8.0f;
        float StoppingDistance = 0.5f;
        float Radius = 0.5f;
        float Height = 2.0f;
        float BaseOffset = 0.0f;           // between the pivot and the ground
        bool AutoBraking = true;
        bool AutoTraverseLinks = true;
        bool AvoidOtherAgents = true;
        int AvoidancePriority = 50;        // low = priority (the others avoid it)
        uint32_t AreaMask = 0xFFFFFFFFu;   // walkable areas

        bool IsStopped = false;

        // Path state
        bool HasPath = false;
        std::vector<glm::vec3> Path;       // corner points (script / old API)
        std::vector<NavPathPoint> PathPoints;
        int CurrentPathIndex = 0;
        glm::vec3 Destination = glm::vec3(0.0f);
        glm::vec3 Velocity = glm::vec3(0.0f);
        float RemainingDistance = 0.0f;
        bool PathComplete = true;          // is it a path reaching the target exactly (otherwise the nearest point)

        // Link traversal
        bool OnLink = false;
        float LinkT = 0.0f;
        glm::vec3 LinkStart{ 0.0f }, LinkEnd{ 0.0f };
        float RepathTimer = 0.0f;

        NavMeshAgentComponent() = default;
        NavMeshAgentComponent(const NavMeshAgentComponent&) = default;
        NavMeshAgentComponent& operator=(const NavMeshAgentComponent&) = default;
    };

    struct NavMeshObstacleComponent
    {
        float Radius = 0.5f;
        glm::vec3 Size = glm::vec3(1.0f);
        glm::vec3 Center = glm::vec3(0.0f);

        bool Carve = true; // whether to carve a hole in the NavMesh

        NavMeshObstacleComponent() = default;
        NavMeshObstacleComponent(const NavMeshObstacleComponent&) = default;
        NavMeshObstacleComponent& operator=(const NavMeshObstacleComponent&) = default;
    };

    enum class NavCollectObjects : int { All = 0, Children };

    // Unity NavMeshSurface: bakes the walkable surface for an agent type (a voxel height field)
    struct NavMeshSurfaceComponent
    {
        int AreaType = 0;                  // default area (0 Walkable, 1 Not Walkable, 2 Jump, 3+ user)
        bool OverrideVoxelSize = false;
        float VoxelSize = 0.166f;
        NavCollectObjects CollectObjects = NavCollectObjects::All;
        float AgentRadius = 0.5f;
        float AgentHeight = 2.0f;
        float MaxSlope = 45.0f;            // degrees
        float StepHeight = 0.4f;
        bool BakeOnPlay = true;            // bake when the game starts (if there is no data / the scene changed)

        NavMeshSurfaceComponent() = default;
        NavMeshSurfaceComponent(const NavMeshSurfaceComponent&) = default;
        NavMeshSurfaceComponent& operator=(const NavMeshSurfaceComponent&) = default;
    };

    // Unity NavMeshModifier: changes the area of this object's (and its children's) geometry or leaves it out of the
    // bake
    struct NavMeshModifierComponent
    {
        bool OverrideArea = true;
        int Area = 1;                      // 1 Not Walkable
        bool IgnoreFromBuild = false;
        bool ApplyToChildren = true;
    };

    // Unity NavMeshModifierVolume: changes the area of the surfaces inside the box (water, mud, a
    // forbidden zone)
    struct NavMeshModifierVolumeComponent
    {
        glm::vec3 Size{ 4.0f, 4.0f, 4.0f };
        glm::vec3 Center{ 0.0f };
        int Area = 1;
    };

    // Unity NavMeshLink: connects two points (a jump, a ladder, a gap); agents cross it
    // automatically
    struct NavMeshLinkComponent
    {
        glm::vec3 StartPoint{ 0.0f, 0.0f, -2.0f };   // local
        glm::vec3 EndPoint{ 0.0f, 0.0f, 2.0f };
        float Width = 0.0f;
        bool Bidirectional = true;
        float CostModifier = -1.0f;        // < 0: area cost
        int Area = 2;                      // 2 Jump
    };
}
