#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Conqueror
{
    class Texture2D;

    struct SDFGlyph
    {
        glm::vec2 UVMin{ 0.0f }, UVMax{ 0.0f };
        glm::vec2 Size{ 0.0f };      // pixels (at the base size, the SDF spread included)
        glm::vec2 Bearing{ 0.0f };   // left, top (at the base size)
        float Advance = 0.0f;        // at the base size
        bool Valid = false;
    };

    // FreeType SDF glyph atlas: glyphs are packed into a single texture on demand. Text is drawn
    // sharp at every size (smoothstep in the shader) and batched with Renderer2D.
    class CQ_API FontAtlas
    {
    public:
        static constexpr float BaseSize = 48.0f;
        static constexpr int SDFSpread = 6;   // distance range of the glyphs (pixels at BaseSize; 8-bit, 128 = edge)

        // Font Asset (.cqfontasset) settings
        struct Options
        {
            std::vector<std::string> Fallbacks;   // missing characters from these fonts in order
            bool Static = false;                  // only the characters in Characters can be used
            std::string Characters;               // the characters generated in advance
            float LineSpacing = 1.0f;
        };
        // Custom Font (.cqcustomfont): grid cells on a texture
        struct BitmapOptions
        {
            std::string Texture, Characters;
            int Columns = 16, Rows = 16;
            float Spacing = 0.0f, LineSpacing = 1.0f;
            std::vector<std::pair<uint32_t, float>> Widths;   // character, the ratio to the cell width
        };

        explicit FontAtlas(const std::string& path);
        FontAtlas(const std::string& path, const Options& options);
        explicit FontAtlas(const BitmapOptions& bitmap);
        ~FontAtlas();

        // Empty path: the default (OpenSans Regular)
        static std::shared_ptr<FontAtlas> Get(const std::string& path = "");
        static void ShutdownAll();
        // How often Get had to ask the file system (automation: none while a loaded font is drawn)
        static uint64_t GetFileLookups();

        bool IsValid() const { return m_Face != nullptr || m_Bitmap != nullptr; }
        // Bitmap font: not SDF, the texture is drawn as it is
        bool IsBitmap() const { return m_Bitmap != nullptr; }
        const SDFGlyph& GetGlyph(uint32_t codepoint);
        float GetKerning(uint32_t left, uint32_t right) const;
        std::shared_ptr<Texture2D> GetTexture();   // loads it if needed
        // 404: the same atlas with a mip chain, for text drawn in the 3D scene (a sign seen from far away shows its 48 px glyphs
        // many times smaller); the UI keeps sampling GetTexture() without mips
        std::shared_ptr<Texture2D> GetMipTexture();

        float GetAscender() const { return m_Ascender; }
        float GetDescender() const { return m_Descender; }
        float GetLineHeight() const { return m_LineHeight; }
        const std::string& GetPath() const { return m_Path; }

        // UTF-8 -> code points
        static void DecodeUTF8(const std::string& text, std::vector<uint32_t>& out);
        // The width of a single line (at the given pixel size)
        float MeasureWidth(const std::vector<uint32_t>& codepoints, size_t begin, size_t end, float fontSize);

    private:
        bool Rasterize(uint32_t codepoint, SDFGlyph& out);
        void InitFace(const std::string& path);
        // The glyphs generated in advance (ASCII + Turkish) are in a disk cache: FreeType SDF generation takes ~200 ms (the first
        // frame of startup). For the same font file / size / FreeType version the result is bit-identical
        bool LoadPreloadCache(const std::string& file);
        void SavePreloadCache(const std::string& file) const;

        std::vector<void*> m_Fallbacks;
        bool m_Static = false;
        float m_LineSpacing = 1.0f;
        std::shared_ptr<Texture2D> m_Bitmap;
        std::string m_Path;
        void* m_Library = nullptr;
        void* m_Face = nullptr;
        std::unordered_map<uint32_t, SDFGlyph> m_Glyphs;
        std::vector<uint8_t> m_Pixels;               // RGBA (RGB white, A = distance)
        int m_Width = 1024, m_Height = 1024;
        int m_CursorX = 1, m_CursorY = 1, m_RowHeight = 0;
        bool m_Dirty = true;
        std::shared_ptr<Texture2D> m_Texture;
        bool m_MipDirty = true;
        std::shared_ptr<Texture2D> m_MipTexture;
        float m_Ascender = 0.0f, m_Descender = 0.0f, m_LineHeight = 0.0f;
        bool m_HasKerning = false;
    };
}
