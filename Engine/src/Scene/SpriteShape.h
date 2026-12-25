#pragma once

#include "Core/Base/Base.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// The counterpart of Unity's 2D SpriteShape: a shape drawn with points (Sprite Shape Controller) + its drawing (Sprite Shape
// Renderer). Sprite Shape Profile (.cqspriteshape): the fill texture tiling the inside of a closed shape and edge sprites
// repeated along the edge; angle ranges choose a different sprite by the edge's direction (grass on top, rock on the side).
// Optionally the Edge Collider 2D / Polygon Collider 2D on the same object is updated to the shape's outline.
namespace Conqueror
{
    class Scene;

    struct SpriteShapeControllerComponent
    {
        std::string Profile;                  // .cqspriteshape
        std::vector<glm::vec2> Points{ { -2.0f, -1.0f }, { 2.0f, -1.0f }, { 2.0f, 1.0f }, { -2.0f, 1.0f } };
        bool Closed = true;                   // closed shape (fill); edge only if open
        bool Smooth = false;                  // the curve between points (Catmull-Rom)
        int Detail = 8;                       // segments between points on the curve
        bool UpdateCollider = true;           // fit the Edge / Polygon Collider 2D points to the shape

        // Runtime cache
        uint64_t CacheHash = 0;
        size_t ColliderHash = 0;
        std::vector<glm::vec2> Outline;       // local outline (the curve sampled)
        std::vector<uint32_t> FillTriangles;
        float Area = 0.0f;                    // signed area (> 0: counter-clockwise)
    };

    struct SpriteShapeRendererComponent
    {
        glm::vec4 Color{ 1.0f };
    };

    namespace SpriteShapes
    {
        // Collider sync (in the editor and in the game)
        CQ_API void Update(Scene& scene);
        CQ_API void Draw(Scene& scene, entt::entity entity);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
        // Computes the outline (again if needed)
        CQ_API const std::vector<glm::vec2>& Outline(SpriteShapeControllerComponent& shape);
    }

    void RegisterSpriteShapeComponents();
}
