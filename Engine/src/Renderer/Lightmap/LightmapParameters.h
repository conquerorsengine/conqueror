#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    // Lightmap Parameters asset (Unity Lightmap Parameters): bake quality per object. The default
    // is chosen in Lighting Settings, an object-specific one in the Mesh Renderer.
    struct LightmapParameters
    {
        int AntiAliasingSamples = 1;      // sub-samples per texel (fewer jaggies at the edges)
        float BackfaceTolerance = 0.9f;   // this share of the rays must hit front faces; otherwise the texel is invalid (filled from the neighbours)
        float Pushoff = 0.02f;            // the ray origin is pushed this far (m) off the surface (shadow acne / leak balance)
        float IndirectSampleScale = 1.0f; // indirect light sample count multiplier
    };

    namespace LightmapParameterAssets
    {
        constexpr const char* Extension = ".cqlmparams";
        // Cached (re-read when the file changes); false and the defaults if not found
        CQ_API bool Load(const std::string& path, LightmapParameters& out);
        CQ_API bool Save(const std::string& path, const LightmapParameters& params);
    }
}
