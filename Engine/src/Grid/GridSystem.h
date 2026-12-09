#pragma once

#include "Core/Base/Base.h"
#include "Grid/GridComponents.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace YAML { class Emitter; class Node; }

namespace Conqueror
{
    class Scene;
    class Entity;
    class Texture2D;

    namespace GridSystem
    {
        // Cell centre (in the grid plane, the grid's local space)
        CQ_API glm::vec2 CellToPlane(const GridComponent& grid, const glm::ivec2& cell);
        CQ_API glm::ivec2 PlaneToCell(const GridComponent& grid, const glm::vec2& point);
        // Plane <-> local 3D (XY: z=height, XZ: y=height)
        CQ_API glm::vec3 PlaneToLocal(const GridComponent& grid, const glm::vec2& point, float height = 0.0f);
        CQ_API glm::vec2 LocalToPlane(const GridComponent& grid, const glm::vec3& local);
        // Cell corners (in the plane, counter-clockwise): rectangle/isometric 4, hexagon 6
        CQ_API void CellCorners(const GridComponent& grid, const glm::ivec2& cell, std::vector<glm::vec2>& corners);

        CQ_API std::vector<glm::ivec2> Neighbors(const GridComponent& grid, const glm::ivec2& cell, bool diagonals = false);
        CQ_API int Distance(const GridComponent& grid, const glm::ivec2& a, const glm::ivec2& b);
        // A*: over walkable tiles (an empty cell is not walkable); the path includes the start and the
        // target, empty if none
        CQ_API std::vector<glm::ivec2> FindPath(const GridComponent& grid, const TilemapComponent& map, const glm::ivec2& start,
                                                const glm::ivec2& goal, int maxIterations = 20000);

        // The tilemap's grid (itself or one of its ancestors); otherwise a default grid
        CQ_API const GridComponent& GridOf(Entity tilemapEntity, Entity* gridEntity = nullptr);
        // World <-> cell (with the tilemap entity's transform)
        CQ_API glm::vec3 CellToWorld(Entity tilemapEntity, const glm::ivec2& cell, float height = 0.0f);
        CQ_API glm::ivec2 WorldToCell(Entity tilemapEntity, const glm::vec3& world);
        // Intersect a ray with the grid plane
        CQ_API bool RaycastPlane(Entity tilemapEntity, const glm::vec3& origin, const glm::vec3& direction, glm::vec3& hit);
        // Cell corners in world space (editor preview); height: the height above the plane
        CQ_API void CellWorldCorners(Entity tilemapEntity, const glm::ivec2& cell, std::vector<glm::vec3>& out, float height = 0.0f);
        // Tile texture (cached; an empty path = nullptr)
        CQ_API std::shared_ptr<Texture2D> TileTexture(const std::string& path);

        // Editing helpers (increase Version)
        CQ_API void SetTile(TilemapComponent& map, const glm::ivec2& cell, int tile, const glm::vec4& color = glm::vec4(1.0f));
        CQ_API void ClearTile(TilemapComponent& map, const glm::ivec2& cell);
        CQ_API int GetTile(const TilemapComponent& map, const glm::ivec2& cell);
        CQ_API void BoxFill(TilemapComponent& map, glm::ivec2 a, glm::ivec2 b, int tile);
        CQ_API void FloodFill(const GridComponent& grid, TilemapComponent& map, const glm::ivec2& start, int tile, int limit = 4096);

        // Auto-tiling: the cell's atlas index (-1 if the tile is not Autotile). Rectangular / isometric
        // grid.
        CQ_API int AutotileIndex(const TilemapComponent& map, const glm::ivec2& cell);
        // Atlas layout (column, row): 16 tiles 4x4, blob 8x6
        CQ_API glm::ivec2 AutotileAtlasSize(int mode);
        // A template PNG for the artist: every atlas cell has a dark border on its unconnected edges, a corner piece at
        // inner corners
        CQ_API bool WriteAutotileTemplate(int mode, int tilePixels, const std::string& path);

        // ---- Tile assets (Unity Tile / Rule Tile / Animated Tile, .cqtile) and Tile Palette (.cqpalette)
        constexpr const char* TileExtension = ".cqtile";
        constexpr const char* PaletteExtension = ".cqpalette";
        CQ_API void EmitTileDefinition(YAML::Emitter& out, const TileDefinition& def);
        CQ_API void ReadTileDefinition(const YAML::Node& node, TileDefinition& def);
        CQ_API bool SaveTileAsset(const std::string& path, const TileDefinition& def);
        // Cached (re-read when the file changes)
        CQ_API bool LoadTileAsset(const std::string& path, TileDefinition& def);
        // Update the palette entries that have an asset from their files (Version increases if they
        // changed)
        CQ_API void SyncTileAssets(TilemapComponent& map);
        // The texture to draw for the cell: the Animated Tile frame, the Rule Tile rule or the tile texture;
        // rotation 0-3 (x90°)
        CQ_API const std::string& ResolveTileTexture(const TilemapComponent& map, const glm::ivec2& cell, int& rotation, double time);

        struct TilePaletteAsset
        {
            GridLayout Layout = GridLayout::Rectangle;
            glm::vec2 CellSize{ 1.0f, 1.0f };
            std::vector<std::string> Tiles;   // .cqtile paths (project-relative)
            // The grid position in the palette (a Unity palette is an editable grid; y up). In the same order as
            // Tiles
            std::vector<glm::ivec2> Positions;
            // An empty grid position (8 tiles per row, top to bottom)
            glm::ivec2 FreePosition() const
            {
                for (int i = 0;; ++i)
                {
                    const glm::ivec2 p(i % 8, -(i / 8));
                    if (std::find(Positions.begin(), Positions.end(), p) == Positions.end())
                        return p;
                }
            }
        };
        CQ_API bool SavePalette(const std::string& path, const TilePaletteAsset& palette);
        CQ_API bool LoadPalette(const std::string& path, TilePaletteAsset& palette);

        // Unity Collider Type Sprite: the opaque area of the texture (0..1, bottom-left origin; alpha > 25 %). false if
        // there is no texture / it cannot be read
        CQ_API bool TileOpaqueBounds(const std::string& texture, glm::vec4& uvMinMax);
        // Unity Tile.gameObject: runtime = true deletes the previews at Play start and instantiates every tile's prefab; false
        // (editor, every frame) updates the previews of the tiles with Instantiate GameObject Runtime Only off as the map changes
        CQ_API void SyncTileObjects(Scene& scene, bool runtime);

        // Tile Palette Focus Mode (editor): 1 = only this tilemap, 2 = the tilemaps of this grid prominent, the others faded.
        // Given again every frame (ends by itself when the panel closes)
        CQ_API void SetEditorFocus(uint32_t tilemapEntity, uint32_t gridEntity, int mode);

        // Drawing
        CQ_API void DrawTilemap2D(Scene& scene, Entity tilemapEntity);
        CQ_API void DrawTilemaps3D(Scene& scene);
        CQ_API void DrawEditorGizmos(Scene& scene, const std::vector<uint32_t>& selection);
        CQ_API void Shutdown();
    }
}
