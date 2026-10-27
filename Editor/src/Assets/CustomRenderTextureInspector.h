#pragma once

#include <string>

namespace Conqueror::Editor::CustomRenderTextureInspector
{
    // Custom Render Texture (.cqcrt): size, shader, update mode, initialisation, double buffering; live
    // preview
    void Draw(const std::string& path);
}
