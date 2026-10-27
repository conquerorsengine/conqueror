#pragma once

#include <string>

namespace Conqueror::Editor::LightingAssetsInspector
{
    // Inspector of the Lighting Settings (.cqlighting) and Lightmap Parameters (.cqlmparams) assets
    void DrawLightingSettings(const std::string& path);
    void DrawLightmapParameters(const std::string& path);
}
