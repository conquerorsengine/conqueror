#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

// The counterpart of Unreal's Data Table: game data tables (items, enemies, levels, effects ...). Formats: .csv
// (the first row is the header, the first column the row key), .json / .yaml (an array of objects or key ->
// object). Tables are cached per path and re-read by themselves when the file changes.
namespace Conqueror
{
    struct DataTableCell
    {
        enum class Kind : int { Text = 0, Number, Bool, Empty };
        Kind Type = Kind::Empty;
        std::string Text;
        double Number = 0.0;
        bool Bool = false;
    };

    struct DataTable
    {
        std::vector<std::string> Columns;                  // Columns[0] = the key column
        std::vector<std::vector<DataTableCell>> Rows;      // every row has Columns.size() cells
        std::unordered_map<std::string, size_t> Index;     // key (lower case) -> row
        std::string Error;

        int ColumnIndex(const std::string& name) const;    // case-insensitive; -1 if none
        const std::vector<DataTableCell>* FindRow(const std::string& key) const;
    };

    namespace DataTables
    {
        // Project-relative or absolute path; on an error an empty table with Error set is returned
        // (never null)
        CQ_API const DataTable& Load(const std::string& path);
        CQ_API bool ParseCSV(const std::string& text, DataTable& out);
        CQ_API bool ParseStructured(const std::string& text, DataTable& out);   // JSON / YAML
        CQ_API DataTableCell MakeCell(const std::string& raw);
        CQ_API void ClearCache();
    }
}
