#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace Conqueror
{
    class Texture2D;
    class Mesh;
    class Material;

    // Terrain texture layer (a channel of the splat map)
    struct TerrainLayer
    {
        std::string TexturePath;            // a plain colour if empty
        std::shared_ptr<Texture2D> Albedo;  // runtime
        glm::vec3 Tint{ 1.0f };
        float Tiling = 12.0f;               // repeat count across the terrain
        float Roughness = 0.85f;
        float Metallic = 0.0f;
        // Terrain Layer asset (.cqterrainlayer, Unity Terrain Layer): if set, the values above come from the
        // file (several terrains share the same layer; changes in the Terrain panel are written to the file)
        std::string Asset;
    };

    // Terrain Collider (Unity): the height field collider of the Terrain on the same object. Without the component the
    // terrain is not solid
    struct TerrainColliderComponent
    {
        std::string PhysicsMaterial;        // .cqphysmat (friction / bounce); the default if empty
    };

    // The counterpart of Unity Terrain: a height map + a 4-layer splat (RGBA weights). Covers the
    // range (0,0,0)-(Width, Height, Length) in local space; moved with the transform.
    struct TerrainComponent
    {
        static constexpr int MaxLayers = 4;

        float Width = 100.0f;
        float Length = 100.0f;
        float Height = 30.0f;               // the highest point (height 1.0)
        int Resolution = 129;               // samples per edge (2^n + 1 recommended)
        int SplatResolution = 256;

        std::vector<float> Heights;         // Resolution^2, 0..1, row = z
        std::vector<uint8_t> Splat;         // SplatResolution^2 * 4 (RGBA weights)
        std::array<TerrainLayer, MaxLayers> Layers;
        int LayerCount = 1;

        bool CastShadows = true;
        bool ReceiveShadows = true;
        bool EnableCollider = true;

        // ---- Runtime (not saved)
        std::shared_ptr<Mesh> RuntimeMesh;
        std::shared_ptr<Texture2D> RuntimeSplat;
        std::shared_ptr<Material> RuntimeMaterial;
        bool MeshDirty = true;              // full rebuild
        bool SplatDirty = true;
        glm::ivec4 DirtyRegion{ 0, 0, -1, -1 }; // partial vertex update (x0, z0, x1, z1)
        uint32_t ColliderVersion = 0;       // for the physics rebuild
        void* RuntimeBody = nullptr;        // Jolt body ID (game mode)
        uint32_t DataVersion = 1;

        TerrainComponent() = default;
        TerrainComponent(const TerrainComponent& other)
            : Width(other.Width), Length(other.Length), Height(other.Height), Resolution(other.Resolution),
              SplatResolution(other.SplatResolution), Heights(other.Heights), Splat(other.Splat), Layers(other.Layers),
              LayerCount(other.LayerCount), CastShadows(other.CastShadows), ReceiveShadows(other.ReceiveShadows),
              EnableCollider(other.EnableCollider)
        {
            // The copy creates its own GPU resources
        }
        TerrainComponent& operator=(const TerrainComponent& other)
        {
            if (this != &other)
            {
                this->~TerrainComponent();
                new (this) TerrainComponent(other);
            }
            return *this;
        }
    };
}
