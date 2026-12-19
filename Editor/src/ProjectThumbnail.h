#pragma once

#include <cstdint>
#include <filesystem>

namespace Conqueror::Editor
{
    // Hub project card thumbnail: crops the given RGBA8 colour texture to a centred 16:9, downscales it and
    // writes a PNG. The hub shows "<project>/Library/thumbnail.png".
    bool WriteProjectThumbnail(uint32_t colorTexture, uint32_t width, uint32_t height, const std::filesystem::path& path,
                               uint32_t outWidth = 960, uint32_t outHeight = 540);
}
