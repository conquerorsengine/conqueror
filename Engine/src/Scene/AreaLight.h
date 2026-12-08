#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

// Area light (Unity HDRP / Unreal Rect Light): a soft light source shaped as a rectangle or a disc. Real
// time: the exact polygon form factor for the diffuse, a representative point + energy normalisation for the
// specular. The light emits along the entity's local +Z (window, ceiling panel, TV screen, neon sign).
namespace Conqueror
{
    class Scene;

    enum class AreaLightShape : int { Rectangle = 0, Disc };

    struct AreaLightComponent
    {
        AreaLightShape Shape = AreaLightShape::Rectangle;
        glm::vec3 Color{ 1.0f };
        float Intensity = 5.0f;           // surface luminance (linear)
        glm::vec2 Size{ 1.0f, 1.0f };     // width, height (disc: diameters); multiplied by the scale
        float Range = 15.0f;
        bool TwoSided = false;
    };

    namespace AreaLights
    {
        CQ_API void Submit(Scene& scene);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
    }

    void RegisterAreaLightComponents();
}
