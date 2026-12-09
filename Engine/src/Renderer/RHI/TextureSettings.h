#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    enum class TextureType : int { Default = 0, NormalMap, Sprite, UI };
    enum class TextureFilter : int { Point = 0, Bilinear, Trilinear };
    enum class TextureWrap : int { Repeat = 0, Clamp, Mirror };
    enum class TextureShape : int { Texture2D = 0, Cube };
    enum class SpriteImportMode : int { Single = 0, Multiple, Polygon };
    enum class TextureResizeAlgorithm : int { Mitchell = 0, Bilinear };
    // Unity Mipmap Filtering: Box (each level the average of 2 x 2 texels of the one above) or Kaiser (a windowed sinc over 12 x 12:
    // fine detail the smaller level cannot hold fades to its average instead of turning into a pattern, levels stay sharper)
    enum class MipmapFilter : int { Box = 0, Kaiser };
    enum class TextureFormatChoice : int { Automatic = 0, RGBA32, RGB24, R8 };
    enum class TextureCompression : int { None = 0, LowQuality, NormalQuality, HighQuality };
    enum class TexturePlatform : int { PC = 0, Web, Mobile };
    inline constexpr int kTexturePlatformCount = 3;

    // Platform tab (Unity Default / PC / Web): if Override is on, it replaces the default on this platform
    struct CQ_API PlatformTextureSettings
    {
        bool Override = false;
        int MaxSize = 4096;
        TextureResizeAlgorithm Resize = TextureResizeAlgorithm::Mitchell;
        TextureFormatChoice Format = TextureFormatChoice::Automatic;
        TextureCompression Compression = TextureCompression::None;
        bool UseCrunch = false;
        int CrunchQuality = 50;
        bool operator==(const PlatformTextureSettings& o) const
        {
            return Override == o.Override && MaxSize == o.MaxSize && Resize == o.Resize && Format == o.Format && Compression == o.Compression &&
                   UseCrunch == o.UseCrunch && CrunchQuality == o.CrunchQuality;
        }
    };

    // Texture import settings (Unity Texture Import Settings). Stored in the "<texture>.meta" side
    // file; Texture2D::Create reads it, the editor writes it with Apply and reloads the texture in
    // place.
    struct CQ_API TextureImportSettings
    {
        TextureType Type = TextureType::Default;
        TextureFilter Filter = TextureFilter::Trilinear;
        TextureWrap Wrap = TextureWrap::Repeat;
        bool Mipmaps = true;
        MipmapFilter MipFilter = MipmapFilter::Box;
        int Anisotropy = 8;              // 1 (off) - 16
        int MaxSize = 4096;              // larger textures are downscaled keeping the aspect ratio
        bool NormalFromGrayscale = false; // NormalMap type: generate the normals from a height (grey) map
        float Bumpiness = 2.0f;
        float PixelsPerUnit = 100.0f;    // The default for the Sprite type
        TextureShape Shape = TextureShape::Texture2D;   // Cube: a .cqcubemap is generated from the image
        SpriteImportMode SpriteMode = SpriteImportMode::Single;
        int PolygonSides = 6;            // Sprite Mode: Polygon
        bool TightMesh = true;           // Mesh Type: Tight (false: Full Rect)
        int ExtrudeEdges = 1;            // extends the draw mesh outward in pixels (0-32)
        bool GeneratePhysicsShape = true;
        TextureResizeAlgorithm Resize = TextureResizeAlgorithm::Mitchell;
        TextureFormatChoice Format = TextureFormatChoice::Automatic;
        TextureCompression Compression = TextureCompression::None;
        bool UseCrunch = false;          // lossy size reduction when the game is built
        int CrunchQuality = 50;
        // Unity Streaming Mipmaps: while Texture Streaming is on (Quality) the texture is uploaded to the GPU only down to
        // the mip level the cameras need; when the budget is exceeded the low-priority ones shrink first
        bool StreamingMipmaps = false;
        int StreamingPriority = 0;       // Mip Map Priority (-128..127)
        // Unity Read/Write: the image's pixels stay readable in the game too (scripts, the sprite physics outline ...). When off, a
        // Crunched texture goes into the game only as .crn (a smaller build)
        bool ReadWrite = false;
        PlatformTextureSettings Platforms[kTexturePlatformCount];

        bool operator==(const TextureImportSettings& o) const;
        bool operator!=(const TextureImportSettings& o) const { return !(*this == o); }

        // The defaults the type suggests (Sprite/UI: no mipmaps, clamp to edge)
        static TextureImportSettings DefaultsFor(TextureType type);
        // The working platform and that platform's effective settings (its size / format / compression if
        // Override is on)
        static TexturePlatform CurrentPlatform();
        TextureImportSettings ForPlatform(TexturePlatform platform) const;
        static std::string MetaPath(const std::string& texturePath);
        // Read the side file (false and the defaults if missing)
        static bool Load(const std::string& texturePath, TextureImportSettings& out);
        bool Save(const std::string& texturePath) const;

        static const char* TypeName(TextureType type);
        static const char* FilterName(TextureFilter filter);
        static const char* WrapName(TextureWrap wrap);
    };
}
