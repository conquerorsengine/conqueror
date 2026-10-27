#pragma once

#include <string>

namespace Conqueror::Editor::PlayableAssetInspector
{
    // Playable Asset (.cqplayable): behaviour script and field values (Unity Playable Asset)
    bool IsPlayable(const std::string& path);
    void Draw(const std::string& path);
}
