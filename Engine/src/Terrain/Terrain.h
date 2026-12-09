#pragma once

#include "Core/Base/Base.h"
#include "TerrainComponent.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <string>

namespace Conqueror
{
    enum class TerrainBrushOp : int
    {
        Raise = 0,
        Lower,
        Smooth,
        Flatten,      // toward the target height
        Noise,
        Paint,        // painting a texture layer
        Count
    };

    struct TerrainBrush
    {
        float Radius = 6.0f;          // local units
        float Strength = 0.5f;        // 0..1
        float Falloff = 0.6f;         // 0 hard edge .. 1 soft
        float TargetHeight = 0.2f;    // Flatten (0..1)
        float NoiseScale = 0.15f;
        int Layer = 0;                // Paint
        // Brush asset (.cqbrush, Unity Terrain Brush): a greyscale mask texture gives the brush its
        // shape
        std::string Brush;
    };

    // Brush asset: mask (white = full effect), falloff, rotation, scale
    struct TerrainBrushAsset
    {
        std::string Mask;             // a greyscale image (empty = round)
        float Falloff = 0.0f;         // extra edge softening on top of the mask (0..1)
        float Rotation = 0.0f;        // degrees
        float Scale = 1.0f;           // radius multiplier
        bool Invert = false;
    };

    // Terrain Layer / Brush asset files
    namespace TerrainAssets
    {
        constexpr const char* LayerExtension = ".cqterrainlayer";
        constexpr const char* BrushExtension = ".cqbrush";
        CQ_API bool LoadLayer(const std::string& path, TerrainLayer& out);   // cached; the Asset field is not kept
        CQ_API bool SaveLayer(const std::string& path, const TerrainLayer& layer);
        CQ_API bool LoadBrush(const std::string& path, TerrainBrushAsset& out);
        CQ_API bool SaveBrush(const std::string& path, const TerrainBrushAsset& brush);
        // A mask sample 0..1 (uv 0..1); false if there is no mask
        CQ_API bool SampleBrushMask(const std::string& maskPath, float u, float v, float& out);
    }

    struct TerrainNoiseSettings
    {
        int Seed = 1337;
        float Frequency = 2.5f;       // along the terrain
        int Octaves = 6;
        float Persistence = 0.5f;
        float Lacunarity = 2.0f;
        float Amplitude = 0.6f;       // 0..1 height
        float BaseHeight = 0.05f;
        bool Ridged = false;
        int ErosionIterations = 0;    // thermal erosion pass
        float IslandFalloff = 0.0f;   // lower toward the edges (0 off)
    };

    class CQ_API TerrainSystem
    {
    public:
        // Create the data (height + splat) at the given resolution
        static void Initialize(TerrainComponent& t, int resolution = 129, float flatHeight01 = 0.0f);
        static void EnsureData(TerrainComponent& t);
        static void Resample(TerrainComponent& t, int newResolution);

        // Update the GPU resources (mesh, splat texture, layer textures) and draw
        static void UpdateGPU(TerrainComponent& t);
        static void Render(TerrainComponent& t, const glm::mat4& transform);

        // Sampling
        static float SampleHeight01(const TerrainComponent& t, float u, float v);
        static float GetHeightLocal(const TerrainComponent& t, float x, float z);
        static glm::vec3 GetNormalLocal(const TerrainComponent& t, float x, float z);
        static bool Raycast(const TerrainComponent& t, const glm::mat4& world, const glm::vec3& origin, const glm::vec3& direction,
                            glm::vec3& outHitWorld, float maxDistance = 10000.0f);
        static void GetLocalBounds(const TerrainComponent& t, glm::vec3& outMin, glm::vec3& outMax);

        // Brushes (centre in local xz, dt seconds)
        static void ApplyBrush(TerrainComponent& t, TerrainBrushOp op, const TerrainBrush& brush, const glm::vec2& centerLocal, float dt);

        // Generation / bulk operations
        static void GenerateNoise(TerrainComponent& t, const TerrainNoiseSettings& settings);
        static void Flatten(TerrainComponent& t, float height01);
        static void SmoothAll(TerrainComponent& t, int iterations = 1);
        static void ThermalErosion(TerrainComponent& t, int iterations, float talus = 0.004f);
        // Automatic painting by slope / height: 0 grass, 1 rock (steep), 2 snow (high), 3 sand
        // (low)
        static void AutoPaint(TerrainComponent& t);
        static void FillLayer(TerrainComponent& t, int layer);

        // Height map import / export (PNG 8/16-bit, RAW 16-bit)
        static bool ImportHeightmap(TerrainComponent& t, const std::filesystem::path& path);
        static bool ExportHeightmap(const TerrainComponent& t, const std::filesystem::path& path);

        // Serialisation helpers (base64)
        static std::string EncodeHeights(const TerrainComponent& t);
        static bool DecodeHeights(TerrainComponent& t, const std::string& data);
        static std::string EncodeSplat(const TerrainComponent& t);
        static bool DecodeSplat(TerrainComponent& t, const std::string& data);

        static void MarkHeightsDirty(TerrainComponent& t, int x0, int z0, int x1, int z1);
        static void ReleaseGPU(TerrainComponent& t);
    };
}
