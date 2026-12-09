#pragma once

#include "Core/Base/Base.h"
#include "Renderer/RenderSettings.h"

#include <glm/glm.hpp>

// Unity Volume / Unreal Post Process Volume: as the camera enters the volume, the post-processing settings
// (exposure, bloom, colour adjustments, vignette, chromatic aberration, film grain, AO, depth of field)
// change smoothly. Global volumes are in effect everywhere; they are applied in priority order from low to
// high.
namespace Conqueror
{
    class Scene;

    enum class VolumeShape : int { Global = 0, Box, Sphere };

    struct PostProcessVolumeComponent
    {
        VolumeShape Shape = VolumeShape::Box;
        glm::vec3 Size{ 10.0f, 10.0f, 10.0f };   // the full size of the box (local, multiplied by the scale)
        float Radius = 5.0f;                      // sphere
        float BlendDistance = 2.0f;               // fades over this distance outside
        float Weight = 1.0f;                      // 0..1
        int Priority = 0;                         // the higher one is applied later
        // Volume Profile (.cqvolume, Unity Volume Profile): if set, the settings below come from the file (a shared
        // profile)
        std::string Profile;

        bool OverrideExposure = false;
        float Exposure = 0.0f;                    // EV

        bool OverrideBloom = false;
        float BloomIntensity = 0.6f;
        float BloomThreshold = 1.0f;
        glm::vec3 BloomTint{ 1.0f };

        bool OverrideColorGrading = false;
        float Contrast = 1.0f;
        float Saturation = 1.0f;
        float Temperature = 0.0f;
        float Tint = 0.0f;
        glm::vec3 ColorFilter{ 1.0f };            // gain (Gain)

        bool OverrideVignette = false;
        float VignetteIntensity = 0.35f;
        float VignetteSmoothness = 0.4f;
        glm::vec3 VignetteColor{ 0.0f };

        bool OverrideChromaticAberration = false;
        float ChromaticAberrationIntensity = 0.3f;

        bool OverrideFilmGrain = false;
        float FilmGrainIntensity = 0.15f;

        bool OverrideAmbientOcclusion = false;
        float AOIntensity = 1.0f;

        // Depth of field (Unreal Post Process Volume / Unity Volume Depth Of Field): rack focus in cinematics
        bool OverrideDepthOfField = false;
        float FocusDistance = 10.0f;              // m
        float Aperture = 2.8f;                    // f-stop (smaller = more blur)
        float FocalLength = 50.0f;                // mm

        // Runtime: the last computed influence (0..1)
        float CurrentInfluence = 0.0f;
    };

    namespace PostProcessVolumes
    {
        // Blends the volumes onto the scene's base settings by the camera's position
        CQ_API PostProcessSettings Resolve(Scene& scene, const PostProcessSettings& base, const glm::vec3& cameraPosition);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
    }

    // Volume Profile asset: the volume's effect settings (Override* and the values) in a separate file, several volumes
    // may share it
    namespace VolumeProfiles
    {
        constexpr const char* Extension = ".cqvolume";
        // The fields that belong to the volume like shape / weight / priority are not in the
        // profile
        CQ_API bool IsProfileField(const std::string& fieldName);
        // Load the profile values into "values" (cached; re-read when the file changes)
        CQ_API bool Load(const std::string& path, PostProcessVolumeComponent& values);
        CQ_API bool Save(const std::string& path, const PostProcessVolumeComponent& values);
    }

    void RegisterPostProcessVolumeComponents();
}
