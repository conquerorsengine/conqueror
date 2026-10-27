#pragma once

#include <string>

namespace Conqueror::Editor::AvatarMaskInspector
{
    // .cqmask Inspector (Unity Avatar Mask): clickable human figure (body parts), skeleton taken from a model with
    // bone-by-bone selection (tree, filter); used in an Animator layer's Mask slot.
    void Draw(const std::string& path);
}
