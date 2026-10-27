#pragma once

#include <functional>
#include <string>

namespace Conqueror::Editor::CubemapInspector
{
    // .cqcubemap Inspector (Unity Legacy Cubemap): source (six faces / panorama), faces in a cross layout with
    // thumbnails (drop / ◎ pick), panorama and resolution, "Use as Skybox".
    void Draw(const std::string& path);
    // Set by EditorLayer: the open scene's sky becomes this cube
    inline std::function<void(const std::string&)> s_UseAsSkybox;
}
