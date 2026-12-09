#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

// Renderers facing the camera:
//  - Billboard Renderer (Unity): a single-textured quad for distant trees / grass / signs (alpha cutout, optional lighting)
//  - Halo (Unity): a soft glow around the object
//  - Lens Flare (URP Lens Flare SRP): a glow, ring, ghosts and streak reaching from the light source to the screen centre;
//    the occlusion is measured with a GPU query, it fades out when it leaves the screen
namespace Conqueror
{
    class Scene;
    class Texture2D;
    struct RenderCamera;

    enum class BillboardAlignment : int { FaceCamera = 0, VerticalAxis };

    struct BillboardRendererComponent
    {
        std::string Texture;
        glm::vec4 Color{ 1.0f };
        glm::vec2 Size{ 1.0f, 1.0f };            // width, height (multiplied by the scale)
        BillboardAlignment Alignment = BillboardAlignment::VerticalAxis;
        bool PivotAtBottom = true;               // trees: the bottom edge at the entity's position
        float AlphaCutoff = 0.5f;
        bool Lit = true;                         // colour with the ambient + sun light
        // Runtime
        std::shared_ptr<Texture2D> TextureRef;
        std::string LoadedTexture;
    };

    struct HaloComponent
    {
        glm::vec3 Color{ 1.0f, 0.85f, 0.55f };
        float Size = 1.0f;                       // radius (metres)
        float Intensity = 1.0f;
    };

    // Lens Flare asset (.cqflare, Unity Lens Flare Data): ordered flare elements
    enum class LensFlareShape : int { Glow = 0, Ring, Hexagon, Circle, Streak };
    struct LensFlareElement
    {
        LensFlareShape Shape = LensFlareShape::Glow;
        glm::vec3 Color{ 1.0f };
        float Size = 0.25f;          // ratio of the screen height
        float Intensity = 1.0f;
        float Position = 0.0f;       // 0 = on the light, 0.5 = the screen centre, 1 = the light's mirror
        int Count = 1;               // tekrar (hayaletler)
        float Spacing = 0.3f;        // position step between repeats
        float Stretch = 1.0f;        // horizontal stretch (streak)
    };
    namespace LensFlareAssets
    {
        constexpr const char* Extension = ".cqflare";
        // Cached (re-read when the file changes)
        CQ_API bool Load(const std::string& path, std::vector<LensFlareElement>& elements);
        CQ_API bool Save(const std::string& path, const std::vector<LensFlareElement>& elements);
        // Elements equivalent to the component's built-in settings (the start of a new asset)
        CQ_API std::vector<LensFlareElement> DefaultElements();
    }

    struct LensFlareComponent
    {
        // Lens Flare asset: if set, the elements come from the file (instead of the Elements
        // settings below)
        std::string Flare;
        glm::vec3 Color{ 1.0f };
        float Intensity = 1.0f;
        float Scale = 1.0f;
        bool UseLightColor = true;               // multiply by the colour of the light on the entity
        bool UseOcclusion = true;
        float OcclusionRadius = 0.25f;           // metres (a screen ratio for a directional light)
        float MaxDistance = 0.0f;                // > 0: fades out beyond this distance

        float GlowSize = 0.25f;                  // ratio of the screen height
        float GlowIntensity = 1.0f;
        float RingSize = 0.22f;
        float RingIntensity = 0.1f;
        int GhostCount = 4;
        float GhostSpacing = 0.3f;               // step from the light toward the screen centre (0..1 = light..mirror)
        float GhostSize = 0.08f;
        float GhostIntensity = 0.25f;
        bool HexagonGhosts = true;
        float StreakLength = 0.6f;
        float StreakIntensity = 0.3f;

        // Runtime: the last measured visibility (0..1)
        float Visibility = 0.0f;
    };

    namespace Billboards
    {
        // At the end of the opaque pass (before the transparents): alpha-cutout billboards
        CQ_API void RenderOpaque(Scene& scene, const RenderCamera& camera);
        // After the transparents and particles: halos and lens flares (additive)
        CQ_API void RenderEffects(Scene& scene, const RenderCamera& camera);
        CQ_API bool GetLocalBounds(Scene& scene, uint32_t entity, glm::vec3& outMin, glm::vec3& outMax);
        CQ_API void Shutdown();
    }

    void RegisterBillboardComponents();
}
