#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

// The counterpart of the URP 2D Renderer:
//  - Light 2D: Global (ambient), Point (with spot angles), Sprite (a cookie texture), Freeform (polygon)
//  - Shadow Caster 2D: a hard shadow from a collider / sprite / custom polygon shape
//  - Sprite Mask: visibility inside / outside with the Sprite Renderer's "Mask Interaction"
// If there is at least one Light 2D in the scene, sprites and tilemaps are multiplied by the light texture;
// if there is none, everything is drawn unlit as before.
namespace Conqueror
{
    class Scene;
    class Texture2D;

    enum class Light2DType : int { Global = 0, Point, Sprite, Freeform };

    struct Light2DComponent
    {
        Light2DType Type = Light2DType::Point;
        glm::vec3 Color{ 1.0f };
        float Intensity = 1.0f;

        // Point / Spot (world units, independent of the scale)
        float InnerRadius = 0.0f;
        float OuterRadius = 5.0f;
        float InnerAngle = 360.0f;        // degrees (360 = a full circle)
        float OuterAngle = 360.0f;
        float FalloffStrength = 0.5f;     // 0 linear .. 1 a sharp centre

        // Sprite light: the texture's colour is projected as light (size: pixels / 100 x scale)
        std::string Sprite;

        // Freeform: a local polygon + a soft edge outward
        std::vector<glm::vec2> Points{ { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
        float FalloffDistance = 0.5f;

        bool Shadows = false;
        float ShadowStrength = 0.8f;      // 0..1 (1 = completely dark)

        // Normal map: the _NormalMap textures in Sprite Editor > Secondary Textures react to this light (Point / Spot)
        bool UseNormalMap = false;
        float NormalDistance = 3.0f;      // the light's height above the sprite plane (world units)
        float VolumeIntensity = 0.0f;     // a light beam visible in a foggy environment (added over the sprites)

        // Runtime
        std::shared_ptr<Texture2D> SpriteTexture;
        std::string LoadedSprite;
    };

    enum class ShadowCasterShape : int { Auto = 0, Custom };

    struct ShadowCaster2DComponent
    {
        bool CastsShadows = true;
        bool SelfShadows = false;         // when off its own surface does not stay in its own shadow
        ShadowCasterShape Shape = ShadowCasterShape::Auto;   // Auto: the 2D collider, otherwise the sprite bounds
        std::vector<glm::vec2> Points{ { -0.5f, -0.5f }, { 0.5f, -0.5f }, { 0.5f, 0.5f }, { -0.5f, 0.5f } };
    };

    struct SpriteMaskComponent
    {
        std::string Sprite;               // a plain rectangle if empty (1x1 x scale)
        float AlphaCutoff = 0.2f;
        float PixelsPerUnit = 100.0f;
        // Runtime
        std::shared_ptr<Texture2D> SpriteTexture;
        std::string LoadedSprite;
    };

    namespace Lighting2D
    {
        // Before the 2D pass: produces the light texture, writes the masks into the stencil and sets up
        // Renderer2D. Returns: are the sprites multiplied by the light (is there a Light 2D in the
        // scene)
        CQ_API bool BeginPass(Scene& scene, const glm::mat4& viewProjection);
        // After the 2D pass: volume lights + reset the Renderer2D light state
        CQ_API void EndPass(Scene& scene, const glm::mat4& viewProjection);
        // The total light at a world point (script / test): shadows not included
        CQ_API glm::vec3 SampleLight(Scene& scene, const glm::vec2& worldPoint);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
        CQ_API void Shutdown();
    }

    void RegisterLighting2DComponents();
}
