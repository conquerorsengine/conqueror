#pragma once

#include "Renderer/RHI/TextureSettings.h"

#include <string>

namespace Conqueror::Editor::AssetInspector
{
    // The Inspector view of the file selected in the Content Browser: textures -> import settings +
    // preview (channels, mip), others -> file information
    void Draw(const std::string& path);
    bool IsTexture(const std::string& path);
    // Automation / tools: write the settings and refresh the loaded texture in place
    bool ApplyTextureSettings(const std::string& path);
    // Apply's non-visual results: Sprite Mode / Mesh Type / Extrude Edges (.cqsprite), Texture Shape: Cube (.cqcubemap)
    void ApplyImportSideEffects(const std::string& path, const TextureImportSettings& settings);
    // Re-read the inspector state after settings changed from outside
    void Invalidate();
}
