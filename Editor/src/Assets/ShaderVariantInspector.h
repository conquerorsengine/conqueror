#pragma once

#include <functional>
#include <string>
#include <vector>

namespace Conqueror::Editor::ShaderVariantInspector
{
    // Shader Variant Collection (.cqshadervariants): materials / shaders to precompile, Warm Up, add to Preloaded Shaders
    void Draw(const std::string& path);
    // The open scene's material and shader files for "Add Shaders Used In Scene" (set by EditorLayer)
    void SetSceneProvider(std::function<std::vector<std::string>()> provider);
}
