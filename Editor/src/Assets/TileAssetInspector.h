#pragma once

#include <string>

namespace Conqueror::Editor::TileAssetInspector
{
    // Inspector of the Tile / Rule Tile / Animated Tile (.cqtile) and Tile Palette (.cqpalette) assets
    void DrawTile(const std::string& path);
    void DrawPalette(const std::string& path);
}
