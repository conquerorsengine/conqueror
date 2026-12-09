#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// A grid-based game system (Unity Grid + Tilemap, with hexagon support): rectangular, pointy /
// flat-top hexagonal and isometric layouts; a tile palette; 2D / 3D drawing; a tile collider;
// neighbours, distance and A* pathfinding.
namespace Conqueror
{
    enum class GridLayout : int { Rectangle = 0, HexagonPointyTop, HexagonFlatTop, Isometric };
    enum class GridPlane : int { XY = 0, XZ };   // XY: 2D games; XZ: 3D table / board games

    struct GridComponent
    {
        GridLayout Layout = GridLayout::Rectangle;
        glm::vec2 CellSize{ 1.0f, 1.0f };   // hexagon: width (between the flat sides) / height (between the corners)
        glm::vec2 CellGap{ 0.0f, 0.0f };
        GridPlane Plane = GridPlane::XY;
        bool ShowGridInEditor = true;
        int EditorGridExtent = 12;          // the cell radius drawn in the editor
    };

    // A Rule Tile rule (Unity Rule Tile): if the 8-neighbour pattern matches, the output texture is
    // used
    struct TileRule
    {
        // Neighbours N, NE, E, SE, S, SW, W, NW (clockwise, from north): 0 = don't care, 1 = this tile, 2 = not
        // this tile
        int Neighbors[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        std::string Texture;   // empty = the tile's texture
        int Rotation = 0;      // 0 fixed; 1 rotated (the pattern is also tried with 90° rotations, the texture rotates with it)
    };

    struct TileDefinition
    {
        std::string Name = "Tile";
        glm::vec4 Color{ 1.0f };
        std::string Texture;
        bool Solid = true;                  // produces a TilemapCollider2D shape (Unity Collider Type: not None)
        bool SpriteCollider = false;        // Unity Collider Type Sprite: the shape is the texture's opaque area (otherwise Grid: the whole cell)
        // Unity Tile Flags
        bool LockColor = false;             // the cell colour does not change while painting (the tile's colour)
        bool LockTransform = false;         // no rotation / flip is applied while painting
        // Unity Tile.gameObject: the prefab instantiated in every cell (a child of the tilemap, at the
        // cell centre)
        std::string GameObject;
        bool GameObjectRuntimeOnly = true;  // Instantiate GameObject Runtime Only: when off it is visible in the editor too (not saved)
        bool Walkable = true;               // pathfinding
        int Cost = 1;                       // the pathfinding cost (>= 1)
        float Height = 0.25f;               // the prism height in 3D drawing
        // Auto-tiling (Godot terrain / Unity Rule Tile): the texture is an atlas, the cell is chosen by its
        // neighbours. 0 none; 1 = 16 tiles (4 edge neighbours, a 4x4 atlas, index = N1|E2|S4|W8); 2 = 47 tiles "blob"
        // (8 neighbours, an 8x6 atlas)
        int Autotile = 0;
        int Terrain = -1;                   // tiles with the same Terrain value connect to each other (-1: only the same tile)
        // Tile asset (.cqtile, Unity Tile asset): if set, the fields above come from the file (updated when the file
        // changes)
        std::string Asset;
        // Rule Tile: the texture of the first matching rule (Texture if none matches)
        std::vector<TileRule> Rules;
        // Animated Tile: the frame textures and the speed (frames / second)
        std::vector<std::string> Frames;
        float FrameRate = 0.0f;
    };

    struct TileCell
    {
        int Tile = 0;                       // the Palette index
        glm::vec4 Color{ 1.0f };            // a colour multiplier per cell
        float Elevation = 0.0f;             // 3D: extra height
        // Cell transform (the Unity Tilemap cell matrix; [ ] rotate, Shift+[ ] flip): bits 0-1 counter-clockwise
        // quarter turns, bit 2 a horizontal flip (flipped first, then rotated). A vertical flip = a horizontal flip +
        // 180°
        uint8_t Transform = 0;
    };

    inline int TileTurns(uint8_t t) { return t & 3; }
    inline bool TileMirrored(uint8_t t) { return (t & 4) != 0; }
    inline uint8_t MakeTileTransform(int turns, bool mirrored) { return (uint8_t)((((turns % 4) + 4) % 4) | (mirrored ? 4 : 0)); }
    // A new operation on the visible tile (on the brush's current state, as in Unity). The texture coordinate uv = R^k(M^m(p)):
    // rotating the image counter-clockwise increases k (decreases it while flipped: M·R = R⁻¹·M), a horizontal flip changes
    // only the flip bit, a vertical flip (= 180° · horizontal flip) changes the flip bit and adds 2 to k
    inline uint8_t RotateTileTransform(uint8_t t, int quarterTurnsCCW)
    {
        return MakeTileTransform(TileTurns(t) + (TileMirrored(t) ? -quarterTurnsCCW : quarterTurnsCCW), TileMirrored(t));
    }
    inline uint8_t FlipTileTransformX(uint8_t t) { return MakeTileTransform(TileTurns(t), !TileMirrored(t)); }
    inline uint8_t FlipTileTransformY(uint8_t t) { return MakeTileTransform(TileTurns(t) + 2, !TileMirrored(t)); }
    // The transform to the in-cell (0..1) texture coordinate
    inline glm::vec2 ApplyTileTransform(uint8_t t, glm::vec2 uv)
    {
        if (TileMirrored(t))
            uv.x = 1.0f - uv.x;
        for (int k = 0; k < TileTurns(t); ++k)
            uv = glm::vec2(uv.y, 1.0f - uv.x);
        return uv;
    }

    struct TilemapComponent
    {
        std::vector<TileDefinition> Palette;
        std::unordered_map<uint64_t, TileCell> Cells;  // key: GridKey(x, y)
        glm::vec4 Tint{ 1.0f };
        int OrderInLayer = 0;
        bool Render3D = false;              // draw the cells as prisms / cubes (a 3D board)
        bool Outline = true;                // 2D: the cell edge lines
        uint32_t Version = 0;               // the edit counter (collider / cache refresh)

        TilemapComponent()
        {
            TileDefinition grass;
            grass.Name = "Grass";
            grass.Color = { 0.36f, 0.72f, 0.33f, 1.0f };
            grass.Solid = false;
            TileDefinition water;
            water.Name = "Water";
            water.Color = { 0.22f, 0.48f, 0.86f, 1.0f };
            water.Solid = false;
            water.Walkable = false;
            water.Height = 0.12f;
            TileDefinition stone;
            stone.Name = "Stone";
            stone.Color = { 0.55f, 0.55f, 0.6f, 1.0f };
            stone.Cost = 2;
            stone.Height = 0.4f;
            TileDefinition wall;
            wall.Name = "Wall";
            wall.Color = { 0.35f, 0.3f, 0.28f, 1.0f };
            wall.Walkable = false;
            wall.Height = 1.0f;
            Palette = { grass, water, stone, wall };
        }
    };

    // A Unity Tile.gameObject instance: a child of the tilemap. The editor preview (GameObjectRuntimeOnly off) is not saved into the
    // scene
    struct TileObjectComponent
    {
        uint64_t Tilemap = 0;          // the tilemap's UUID
        int CellX = 0, CellY = 0;
        bool EditorPreview = false;
    };

    // The inverse cell transform: the visible cell position (0..1) <- the texture coordinate
    inline glm::vec2 InverseTileTransform(uint8_t t, glm::vec2 uv)
    {
        for (int k = 0; k < TileTurns(t); ++k)
            uv = glm::vec2(1.0f - uv.y, uv.x);
        if (TileMirrored(t))
            uv.x = 1.0f - uv.x;
        return uv;
    }

    struct TilemapCollider2DComponent
    {
        float Friction = 0.4f;
        float Restitution = 0.0f;
        bool IsTrigger = false;
        std::string PhysicsMaterial;   // .cqphysmat2d
    };

    inline uint64_t GridKey(int x, int y)
    {
        return ((uint64_t)(uint32_t)x << 32) | (uint32_t)y;
    }
    inline glm::ivec2 GridKeyToCell(uint64_t key)
    {
        return { (int)(int32_t)(uint32_t)(key >> 32), (int)(int32_t)(uint32_t)(key & 0xFFFFFFFFu) };
    }
}
