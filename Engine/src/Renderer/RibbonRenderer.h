#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Texture2D;

    // Camera-facing ribbon renderer (Line Renderer, Trail Renderer). Builds a triangle strip on the
    // CPU from points; drawn in the transparent pass (after the opaque geometry).
    class CQ_API RibbonRenderer
    {
    public:
        struct Point
        {
            glm::vec3 Position;
            float Width;
            glm::vec4 Color;
        };

        struct Params
        {
            bool AlignToView = true;          // false: perpendicular to ViewNormal (TransformZ alignment)
            glm::vec3 ViewNormal{ 0, 0, 1 };
            bool TileTexture = false;         // UV.x = distance / width
            bool Additive = false;
            bool Loop = false;
            float Emissive = 1.0f;
            std::shared_ptr<Texture2D> Texture;
        };

        static void Draw(const std::vector<Point>& points, const Params& params);
        static std::shared_ptr<Texture2D> LoadTexture(const std::string& path);
        static void Shutdown();
    };
}
