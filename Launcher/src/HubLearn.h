#pragma once

#include <string>
#include <vector>

namespace Conqueror::Launcher
{
    struct LearnGuide
    {
        const char* Title;
        const char* Icon;
        const char* Summary;
        const char* Body;   // simple markup: "# heading", "- item", "```" code block, empty line
    };

    const std::vector<LearnGuide>& GetGuides();
    // Draw the marked-up text with ImGui
    void DrawMarkup(const char* text);
    // nativebridge script API reference (category + search)
    void DrawApiReference(std::string& search);
}
