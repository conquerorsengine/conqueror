#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    // A Skinning Editor bone (pixels, relative to the bottom-left corner of the slice rectangle)
    struct SpriteBone
    {
        std::string Name;
        int Parent = -1;
        glm::vec2 Position{ 0.0f };
        glm::vec2 Tip{ 0.0f };
        // Unity Bone Influence / Sprite Influence: when off the bone does not affect this sprite's vertices (leaves the
        // weights, Auto Weights does not use it); the bone stays in the skeleton
        bool Influence = true;
    };

    // Skinning Editor data: bones, mesh and at most 4 bone weights per vertex
    struct SpriteSkinData
    {
        std::vector<SpriteBone> Bones;
        std::vector<glm::vec2> Vertices;       // pixels, relative to the slice
        std::vector<uint32_t> Indices;         // triangles
        std::vector<glm::ivec4> BoneIndex;     // -1: none
        std::vector<glm::vec4> BoneWeight;
    };

    // A sub-sprite inside a texture (a Unity "Sprite Mode: Multiple" slice)
    struct SpriteDef
    {
        std::string Name;
        glm::vec4 Rect{ 0.0f };        // pixels: x, y (bottom-left origin), width, height
        glm::vec2 Pivot{ 0.5f };       // 0..1 inside the rectangle
        glm::vec4 Border{ 0.0f };      // 9-slice borders (pixels): left, bottom, right, top
        // Custom Outline (the draw mesh) and Custom Physics Shape (Polygon Collider 2D): polygons, pixels,
        // relative to the slice
        std::vector<std::vector<glm::vec2>> Outlines;
        std::vector<std::vector<glm::vec2>> PhysicsShapes;
        SpriteSkinData Skin;
        // The triangles of Outlines (3 vertices each, pixels); generated on load, not saved
        std::vector<glm::vec2> OutlineTriangles;
    };

    // The "<texture>.cqsprite" meta file: slices, pixels per unit, filter.
    class CQ_API SpriteSheet
    {
    public:
        enum class Filter : int { Bilinear = 0, Point };

        std::string TexturePath;
        float PixelsPerUnit = 100.0f;
        Filter FilterMode = Filter::Bilinear;
        std::vector<SpriteDef> Sprites;
        // Secondary Textures (Unity Sprite Editor): name (_NormalMap, _MaskTex ...) and
        // project-relative path
        struct SecondaryTexture { std::string Name; std::string Path; };
        std::vector<SecondaryTexture> SecondaryTextures;
        bool FullRectMesh = false;     // Mesh Type: Full Rect (Custom Outline is ignored)
        int ExtrudeEdges = 0;          // the draw mesh extends outward by this many pixels (so the bilinear edge is not cut)

        const SpriteDef* Find(const std::string& name) const;
        SpriteDef* Find(const std::string& name);
        // The Sprite Renderer's slice: if the name is empty (Sprite Mode: Single), a single slice covering the whole texture (Custom Outline /
        // Physics Shape / Skin on it)
        const SpriteDef* FindForSprite(const std::string& name, const glm::vec2& textureSize) const;
        std::string MakeUniqueName(const std::string& base) const;

        bool Save() const;
        bool Load();

        static std::filesystem::path MetaPathFor(const std::string& texturePath);
        // Cached access; reloaded when the meta file changes (returns an empty sheet if missing)
        static std::shared_ptr<SpriteSheet> Get(const std::string& texturePath);
        static void Invalidate(const std::string& texturePath);

        // ---- Slicing helpers (RGBA8, row 0 = top; returns: pixels x,y(bottom-left),w,h)
        static std::vector<glm::vec4> SliceGrid(int texWidth, int texHeight, glm::ivec2 cellSize, glm::ivec2 offset, glm::ivec2 padding,
                                                const uint8_t* rgba = nullptr, bool skipEmpty = true);
        static std::vector<glm::vec4> SliceAutomatic(const uint8_t* rgba, int width, int height, int minSize = 4, uint8_t alphaThreshold = 1);
        // The outlines of the slice's non-transparent regions (pixels, relative to the slice). tolerance 0..1: 1 the most detailed (Unity
        // Outline Tolerance)
        static std::vector<std::vector<glm::vec2>> GenerateOutline(const uint8_t* rgba, int width, int height, const glm::vec4& rect, float tolerance,
                                                                   uint8_t alphaThreshold = 1);
        // Outlines -> OutlineTriangles
        static void BuildOutlineTriangles(SpriteDef& sprite, int extrude = 0);
        // Trim the rectangle from the transparent edges
        static glm::vec4 Trim(const uint8_t* rgba, int width, int height, const glm::vec4& rect, uint8_t alphaThreshold = 1);

    private:
        std::filesystem::file_time_type m_LoadedTime{};
    };
}
