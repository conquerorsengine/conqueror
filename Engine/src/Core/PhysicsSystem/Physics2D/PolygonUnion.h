#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <vector>

// 2D polygon union (Composite Collider 2D):
//  - If all sources are axis-aligned rectangles (tile map, boxes): an EXACT union on a coordinate-compressed grid
//  - Otherwise sampling on a grid with cell size "cellSize" + Douglas-Peucker simplification (slopes stay straight)
// In the contours the filled region is to the LEFT of every edge: outer contours counter-clockwise, holes clockwise
// (the one-sided normal of a Box2D chain faces the empty side).
namespace Conqueror::PolygonUnion
{
    struct Result
    {
        std::vector<std::vector<glm::vec2>> Loops;   // closed contours
        std::vector<glm::vec4> Boxes;                // "Polygons" mode: rectangles covering the union (minX, minY, maxX, maxY)
        bool Exact = false;                          // the rectangle path was used
    };

    CQ_API Result Build(const std::vector<std::vector<glm::vec2>>& polygons, float cellSize, bool wantBoxes);
    CQ_API float SignedArea(const std::vector<glm::vec2>& loop);
}
