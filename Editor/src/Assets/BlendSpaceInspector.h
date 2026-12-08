#pragma once

#include <string>

namespace Conqueror::Editor::BlendSpaceInspector
{
    // .cqblendspace Inspector (Unreal's Blend Space / Blend Space 1D editor): axis names and ranges, samples on a grid
    // (clip points: drag, double-click to add, right-click to delete), a preview point and the clip weights at that
    // point, the sample table. Put into the "Blend Space" field of a Blend Tree state in the Animator.
    void Draw(const std::string& path);
}
