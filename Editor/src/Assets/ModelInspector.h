#pragma once

#include <string>

namespace Conqueror::Editor::ModelInspector
{
    // Inspector of a model file (.fbx .gltf .glb .obj ...) (Unity Model Import Settings): mesh / material / animation
    // information, Materials: "Extract Materials" and a remap slot for each material (Remapped Materials, <model>.meta).
    bool IsModel(const std::string& path);
    void Draw(const std::string& path);
}
