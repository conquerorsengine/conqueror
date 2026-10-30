#pragma once

#include "AISystem/Navigation/NavMesh.h"
#include <vector>
#include <glm/glm.hpp>

namespace Conqueror
{
    class NavDebug
    {
    public:
        // Used to render the NavMesh polygons
        static void DrawNavMesh(const NavMesh& navMesh);
        
        // Used to draw the path returned by the A* pathfinding
        static void DrawPath(const std::vector<glm::vec3>& path);
        
        // To draw the character's view cone or steering target
        static void DrawAgentGizmos(const glm::vec3& position, const glm::vec3& velocity, const glm::vec3& destination);
    };
}
