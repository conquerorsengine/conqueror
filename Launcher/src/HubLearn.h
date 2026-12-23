#pragma once

#include <string>
#include <vector>

namespace Conqueror::Launcher
{
    // Liste 2 items 388 / 389: one source for the Hub's Learn section and the repository's Docs folder. Every guide is a Markdown page
    // in Docs/Learn (copied next to the executables as Docs/Learn): its first line "# Title", then
    // "<!-- icon: <name> | summary: <one line> -->", then the body. Without the folder the built-in short guides are shown
    struct LearnGuide
    {
        std::string Title;
        std::string Icon;
        std::string Summary;
        std::string Body;   // Markdown subset: # / ## / ### headings, - and 1. lists, > notes, | tables |, ``` code blocks, **bold** and `code`
    };

    const std::vector<LearnGuide>& GetGuides();
    // Draw the marked-up text with ImGui
    void DrawMarkup(const std::string& text);
    // nativebridge script API reference (category + search)
    void DrawApiReference(std::string& search);
}
