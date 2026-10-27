#pragma once

#include <string>

namespace Conqueror::Editor::CsvGridInspector
{
    // Data Table (.cqdatatable) and Curve Table (.cqcurvetable): grid editor (the first column is the
    // row name)
    bool IsGrid(const std::string& path);
    void Draw(const std::string& path);
}
