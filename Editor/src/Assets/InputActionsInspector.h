#pragma once

#include <string>

namespace Conqueror::Editor::InputActionsInspector
{
    // The Input Actions asset (.cqinputactions) in the Inspector: Edit Asset, Project-wide Actions assignment, control
    // schemes, a summary of the maps and actions (type, control, binding count, interactions)
    void Draw(const std::string& path);
}
