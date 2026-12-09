#pragma once

#include <string>

namespace Conqueror::Editor::AnimatorOverrideInspector
{
    // .cqoverride Inspector (Unity Animator Override Controller): the base Animator Controller, a model to get the clip
    // list from, a replacement clip for every clip in the base controller (Original -> Override). The Animation
    // component's Controller slot takes this file too: states, transitions and parameters come from the base, the clips
    // from here
    void Draw(const std::string& path);

    // Default file contents (Create > Animation > Animator Override Controller)
    std::string DefaultContent();
}
