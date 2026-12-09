#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Data assets whose fields are defined by a table: the Create menu entry, the Content Browser icon, the Inspector and
// the file format (YAML) come from this table; each type's runtime reads it with Load in its own code.
namespace Conqueror::SimpleAssets
{
    enum class FieldType { Float, Int, Bool, Text, Multiline, Color, Vec3, Choice, Asset, Table };

    struct Column
    {
        std::string Name;
        FieldType Type = FieldType::Text;
        std::string Default;
        std::vector<std::string> Options;   // Choice: options; Asset: extensions
    };

    struct Field
    {
        std::string Name;
        FieldType Type = FieldType::Float;
        std::string Default;
        std::string Tooltip;
        float Min = 0.0f, Max = 0.0f;       // a slider if Min < Max
        std::vector<std::string> Options;   // Choice: options; Asset: extensions
        std::vector<Column> Columns;        // Table
    };

    struct Def
    {
        std::string Kind;                   // the "Asset" value in the file and the Create type
        std::string Extension;
        std::string Label;
        std::string Category;
        std::string Submenu;
        const char* Icon = "";
        uint32_t Color = 0xffffffff;        // IM_COL32 layout
        std::string Tooltip;
        std::vector<Field> Fields;
    };

    struct Data
    {
        std::map<std::string, std::string> Values;
        std::map<std::string, std::vector<std::vector<std::string>>> Tables;

        CQ_API std::string Str(const std::string& name, const std::string& def = "") const;
        CQ_API float Float(const std::string& name, float def = 0.0f) const;
        CQ_API int Int(const std::string& name, int def = 0) const;
        CQ_API bool Bool(const std::string& name, bool def = false) const;
        CQ_API glm::vec4 Color(const std::string& name, const glm::vec4& def = glm::vec4(1.0f)) const;
        CQ_API glm::vec3 Vec3(const std::string& name, const glm::vec3& def = glm::vec3(0.0f)) const;
        CQ_API const std::vector<std::vector<std::string>>& Table(const std::string& name) const;
    };

    CQ_API const std::vector<Def>& All();
    CQ_API const Def* ForExtension(const std::string& extension);
    CQ_API const Def* ForKind(const std::string& kind);
    CQ_API bool IsKind(const std::string& path, const char* kind);
    CQ_API Data Defaults(const Def& def);
    // The path may be project-relative; returned from the cache unless the file changed. Missing fields are
    // filled with the defaults.
    CQ_API bool Load(const std::string& path, Data& out);
    CQ_API bool Save(const std::string& path, const Def& def, const Data& data);
    // The files of this type in the project (absolute paths)
    CQ_API std::vector<std::string> FindAll(const char* kind);
    // Table cell helpers
    CQ_API std::string Cell(const std::vector<std::string>& row, size_t index, const std::string& def = "");
    CQ_API float CellFloat(const std::vector<std::string>& row, size_t index, float def = 0.0f);
    CQ_API bool CellBool(const std::vector<std::string>& row, size_t index, bool def = false);
}
