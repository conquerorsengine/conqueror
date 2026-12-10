#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

// Unity URP/HDRP Decal Projector: projects a texture onto the surfaces in a box volume (bullet holes, stains, road
// markings, graffiti).
namespace Conqueror
{
    class Scene;
    class Texture2D;

    struct DecalProjectorComponent
    {
        std::string Texture;                       // albedo + alpha
        glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f }; // multiplier; alpha = opacity
        glm::vec3 Size{ 1.0f, 1.0f, 1.0f };        // width, height, projection depth (local -Z)
        glm::vec2 Tiling{ 1.0f, 1.0f };
        glm::vec2 Offset{ 0.0f, 0.0f };
        float AngleFade = 80.0f;                   // degrees: fades on steeper surfaces
        float Emission = 0.0f;
        // Runtime
        std::shared_ptr<Texture2D> RuntimeTexture;
        std::string LoadedPath;
    };

    namespace Decals
    {
        // Called after the opaque geometry (RenderScene3D)
        CQ_API void Render(Scene& scene);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
    }

    void RegisterDecalComponents();
}
