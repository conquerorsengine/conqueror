#pragma once

#include "Core/Assets/SimpleAsset.h"

#include <functional>
#include <string>

namespace Conqueror::Editor::SimpleAssetInspector
{
    // Inspector of a table-defined asset (fields from the SimpleAssets definition)
    bool IsSimpleAsset(const std::string& path);
    void Draw(const std::string& path);
    // Type-specific extra interface (buttons, preview); drawn below the fields
    using Extra = std::function<void(const std::string& path, SimpleAssets::Data& data)>;
    void RegisterExtra(const std::string& kind, Extra extra);
    // Creates the file with default values
    bool CreateDefault(const SimpleAssets::Def& def, const std::string& path);
}
