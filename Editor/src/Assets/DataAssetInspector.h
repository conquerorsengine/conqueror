#pragma once

#include <string>

namespace Conqueror::Editor::DataAssetInspector
{
    // Data Asset (.cqdata): class / script, field values (the same editor as the script component), use from
    // scripts
    void Draw(const std::string& path);
}
