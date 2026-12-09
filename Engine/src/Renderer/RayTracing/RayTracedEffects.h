#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>

// Ray-traced reflections and ambient occlusion (316; Unity HDRP Ray-Traced Reflections / Ray-Traced Ambient Occlusion, Unreal's
// ray-traced reflections and AO). The scene BVH of Path Tracing and Ray Traced GI (Renderer/RayTracing/RayTracingScene) is traced
// with a compute shader: objects outside the screen and hidden ones reflect too, and the occlusion also comes from geometry outside
// the screen. The scene must have been updated that frame with RayTracingScene::Update (Scene.cpp, while the settings are on). The
// outputs are in the same format as the post-processing's screen-space effects: the reflection goes into SSR's accumulation /
// composite passes, the AO into SSAO's blur pass.
namespace Conqueror
{
    namespace RayTracedEffects
    {
        // Are compute shaders and the scene BVH available (GL 4.3+ or a translation layer with compute)
        CQ_API bool Supported();

        struct ReflectionInputs
        {
            uint32_t Scene = 0;        // HDR scene colour (hits visible on screen are read from here)
            uint32_t Depth = 0;        // scene depth (full resolution)
            uint32_t Normal = 0;       // xy octahedral world normal, z roughness, w 2 + metallic (the SSR attachment)
            glm::mat4 ViewProj{ 1.0f };   // the (jittered) projection x view the scene was drawn with
            glm::vec3 CameraPos{ 0.0f };
            float MaxDistance = 40.0f;
            float MaxRoughness = 0.6f;
            uint32_t Frame = 0;
        };
        // color: RGBA16F (the premultiplied reflection colour x confidence, a confidence), hit: R16F (the distance from the surface
        // to the reflected point, 0 = no hit). The size is read from the target. false: not supported / the scene is empty (the
        // caller falls back to the screen-space trace)
        CQ_API bool TraceReflections(const ReflectionInputs& in, uint32_t color, uint32_t hit);

        struct AOInputs
        {
            uint32_t Depth = 0;
            glm::mat4 ViewProj{ 1.0f };
            glm::vec3 CameraPos{ 0.0f };
            float Radius = 0.6f;
            float Intensity = 1.0f;
            float Power = 1.5f;
            int Rays = 4;
            uint32_t Frame = 0;
        };
        // ao: R8 (1 = no occlusion), the same meaning as SSAO (Intensity / Power are applied the
        // same)
        CQ_API bool TraceAO(const AOInputs& in, uint32_t ao);

        // The number of rays traced in the last frame (reflection, AO; inspection / tests)
        CQ_API void GetLastCounts(uint32_t& reflectionPixels, uint32_t& aoPixels);
    }
}
