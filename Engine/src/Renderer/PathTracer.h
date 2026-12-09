#pragma once

#include "Core/Base/Base.h"

#include <cstdint>

// Path Tracer (Unreal's Path Tracing view mode): the scene's triangles are arranged into a BVH on the CPU, rays are traced on the GPU with a
// compute shader. One sample per pixel is added every frame; when the camera or the scene changes the accumulation starts over. Direct
// light: the sun and point lights, spot and area lights (with a shadow ray), the sky the engine's ambient light setting, material: Lambert +
// GGX (colour / metal / roughness / emission).
namespace Conqueror
{
    class Scene;
    struct RenderCamera;

    namespace PathTracer
    {
        struct Settings
        {
            int MaxBounces = 5;
            int SamplesPerFrame = 1;
            int MaxSamples = 4096;            // stops when it reaches this number
            float MaxPathIntensity = 24.0f;   // the upper limit of an indirect light sample (Unreal Max Path Intensity): firefly dots
            // 315: while moving the accumulation does not start over, the previous frames' are carried into the new view (the
            // temporal accumulation of real-time path tracing; when off it restarts on every move like Unreal's Path Tracing
            // view)
            bool TemporalAccumulation = true;
        };

        CQ_API Settings& GetSettings();
        // target: an RGBA16F texture (the size is read from the texture); the accumulated mean linear HDR colour is written. The
        // lights and the environment are what was given to Renderer3D this frame (the scene must have been drawn with raster first).
        // camera: the unjittered (TAA-less) camera. depth: this frame's raster scene depth (0: no denoising). 299: with few samples
        // (the accumulation starts over when the camera / scene changes, 1 sample while moving) the result is cleaned with an
        // edge-preserving à-trous filter (like SVGF's spatial part); the filter shrinks as the samples grow, after 128 samples the
        // accumulated image is not touched (like Blender's Viewport denoising)
        CQ_API bool Render(Scene& scene, const RenderCamera& camera, uint32_t target, uint32_t depth = 0);
        CQ_API void Reset();
        CQ_API int GetSampleCount();
        CQ_API int GetTriangleCount();
    }
}
