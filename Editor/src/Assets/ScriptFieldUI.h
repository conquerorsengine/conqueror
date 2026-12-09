#pragma once

#include "Scripting/ScriptTypes.h"

#include <map>
#include <string>
#include <vector>

// Shared Inspector editor for script fields (the script component and the Data Asset use the same UI).
// Attributes (like Unity): [Range(a, b)], [Tooltip("...")], [Header("...")], [Space], [Asset(".cqdata")]:
// the text field becomes a file slot (a path box + drag and drop from the Content Browser + a ◎ picker).
namespace Conqueror::Editor::ScriptFieldUI
{
    bool ParseRange(const std::vector<std::string>& attrs, float& mn, float& mx);
    std::string Quoted(const std::vector<std::string>& attrs, const char* prefix);
    std::string Tooltip(const std::vector<std::string>& attrs);
    bool HasSpace(const std::vector<std::string>& attrs);
    // [Asset(".cqdata")] / [Asset(".png;.jpg")]: file filter (empty if none)
    std::string AssetFilter(const std::vector<std::string>& attrs);
    std::string PrettyName(const std::string& name);

    // A single field value; true if it changed
    bool DrawValue(const char* id, Scripting::ScriptValue& value, const Scripting::ScriptFieldInfo& field);

    // The field table (header / space / tooltip / modified mark / right click "Reset to Default"); overrides keeps
    // only values that differ from the default. True if it changed
    bool DrawFieldTable(const char* id, const std::vector<Scripting::ScriptFieldInfo>& fields,
                        std::map<std::string, Scripting::ScriptValue>& overrides);
}
