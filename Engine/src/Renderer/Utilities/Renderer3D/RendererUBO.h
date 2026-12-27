#pragma once

#include <glm/glm.hpp>
#include <cstdint>

namespace Conqueror
{
    // std140 layout: must be EXACTLY the same as Shaders/Include/FrameData.glsl. Since all members
    // are vec4 / mat4, the C++ layout matches std140.
    constexpr int kMaxCascades = 4;
    constexpr int kMaxPointLights = 64;
    constexpr int kMaxSpotLights = 32;
    constexpr int kMaxAreaLights = 16;

    struct FrameUBO
    {
        glm::mat4 View;
        glm::mat4 Projection;
        glm::mat4 ViewProjection;
        glm::mat4 InvView;
        glm::mat4 InvProjection;
        glm::vec4 CameraPosTime;
        glm::vec4 ScreenSize;

        glm::vec4 AmbientSkyColor;
        glm::vec4 AmbientEquatorColor;
        glm::vec4 AmbientGroundColor;
        glm::ivec4 AmbientParams;
        glm::vec4 IrradianceSH[9];
        glm::vec4 IBLParams;

        glm::vec4 FogColor;
        glm::vec4 FogParams;
        glm::vec4 FogParams2;

        glm::vec4 SunDirection;
        glm::vec4 SunColor;

        glm::vec4 ShadowParams;
        glm::vec4 ShadowParams2;
        glm::vec4 ShadowColor;
        glm::mat4 LightSpace[kMaxCascades];
        glm::vec4 CascadeSplits;
        glm::vec4 CascadeTexelWorld;
        glm::vec4 CascadeRects[kMaxCascades];

        glm::ivec4 FeatureFlags;
        glm::ivec4 DebugParams;   // x: view mode (0 normal, 1 unlit, 2 normals, 3 lighting only, 4 metal/rough, 5 AO), y: area light count
        glm::vec4 RenderParams;   // x: material texture mip bias (the upscaler's internal resolution: log2(scale), 0 at native), y, z, w: GetCurrentTemporalDetailLodBias / NearDetailLod / RawFrames

        // Ray Traced GI probe volume (RayTracedGI): zero = off
        glm::vec4 GIVolume0;      // xyz the smallest cell, w the probe spacing
        glm::vec4 GIVolume1;      // xyz probe count, w the atlas layer column
        glm::vec4 GIVolume2;      // x normal offset, y view offset, z intensity, w sky leak

        glm::vec4 CameraMotion;   // xyz the eye's movement since the previous frame (world), w the centre's shift by turning (pixels)
    };
    static_assert(sizeof(FrameUBO) == 1168, "FrameUBO must match std140 CQ_FrameBlock");

    struct GPUPointLight
    {
        glm::vec4 PositionRange;
        glm::vec4 ColorIntensity;
        glm::vec4 Attenuation;
        glm::vec4 Profile0{ 1.0f }, Profile1{ 1.0f };   // Light Profile (8 samples)
    };

    struct GPUSpotLight
    {
        glm::vec4 PositionRange;
        glm::vec4 ColorIntensity;
        glm::vec4 DirectionCosOuter;
        glm::vec4 AttenuationCosInner;
        glm::vec4 Profile0{ 1.0f }, Profile1{ 1.0f };   // Light Profile (8 samples)
    };

    // Rectangle / disc area light: centre + half width / height vectors, the light emits along +Z (right x up)
    struct GPUAreaLight
    {
        glm::vec4 PositionRange;
        glm::vec4 ColorIntensity;     // w: two-sided
        glm::vec4 Right;              // xyz half width vector, w: shape (0 rectangle, 1 disc)
        glm::vec4 Up;                 // xyz half height vector
    };

    struct LightsUBO
    {
        GPUPointLight PointLights[kMaxPointLights];
        GPUSpotLight SpotLights[kMaxSpotLights];
        GPUAreaLight AreaLights[kMaxAreaLights];
    };
    static_assert(sizeof(LightsUBO) == kMaxPointLights * 80 + kMaxSpotLights * 96 + kMaxAreaLights * 64, "LightsUBO must match std140 CQ_LightBlock");
}
