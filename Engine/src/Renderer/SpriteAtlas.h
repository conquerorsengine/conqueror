#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Texture2D;

    // Sprite Atlas (Unity Sprite Atlas): the images in the list (and all images in the folders) are packed into a single
    // texture. Sprite Renderers use the atlas texture when drawing these images (fewer texture changes / draw calls). The
    // package is written next to the asset as "<atlas>.cqspriteatlas.png" (it goes with the game), the placements are in the
    // asset file.
    struct SpriteAtlasAsset
    {
        std::vector<std::string> Objects;   // image or folder paths (project-relative)
        int Padding = 4;                    // pixels between sprites (filled by bleeding the edges)
        int MaxSize = 2048;
        bool PointFilter = false;           // pixel art
        bool IncludeInBuild = true;         // if off, the atlas is not used at run time
        // The packing result
        struct Entry { std::string Source; glm::ivec4 Rect{ 0 }; };   // project-relative source, the atlas pixel (x, y bottom-left, w, h)
        std::vector<Entry> Packed;
        glm::ivec2 PackedSize{ 0 };
    };

    namespace SpriteAtlases
    {
        constexpr const char* Extension = ".cqspriteatlas";

        CQ_API bool Load(const std::string& path, SpriteAtlasAsset& out);
        CQ_API bool Save(const std::string& path, const SpriteAtlasAsset& atlas);
        // Gather the images, pack them, write the PNG and the placements. False on an error (error is
        // filled)
        CQ_API bool Pack(const std::string& path, std::string* error = nullptr);
        // Repack if the sources are newer than the package (or there is no package); all atlases in the project
        // (before Play / Build)
        CQ_API int PackAllIfStale();
        CQ_API std::string PackedTexturePath(const std::string& atlasPath);

        // Runtime: if an image is packed into an atlas, the atlas texture and the image's rectangle in the
        // atlas
        struct Lookup
        {
            std::shared_ptr<Texture2D> Texture;
            glm::vec2 Offset{ 0.0f };   // pixels
            glm::vec2 Size{ 0.0f };     // the atlas size
        };
        CQ_API bool Find(const std::string& sourceTexturePath, Lookup& out);
        // The atlas files changed (packing, deletion): the table is rebuilt
        CQ_API void Invalidate();
        CQ_API void Shutdown();
    }
}
