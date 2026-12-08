#pragma once

#include <imgui.h>

#include <filesystem>
#include <string>
#include <vector>

// Shared fields for the asset Inspectors (std::string text box, Unity-style object slot)
namespace Conqueror::Editor::AssetUI
{
    bool InputString(const char* id, std::string& value, ImGuiInputTextFlags flags = 0);
    bool InputMultiline(const char* id, std::string& value, const ImVec2& size, ImGuiInputTextFlags flags = 0);

    // Project-relative path <-> absolute path
    std::filesystem::path Resolve(const std::string& projectRelative);
    std::string ToProjectRelative(const std::filesystem::path& absolute);

    // Object slot: a name box (accepts drops from the Content Browser) + a ◎ picker. value is a project-relative
    // path; true when it changes.
    bool AssetSlot(const char* id, const std::string& typeName, const std::vector<std::string>& extensions, std::string& value);

    // Start of a two-column property table row (label left, value right; the caller draws the value)
    bool BeginProperties(const char* id, float labelWidth = 150.0f);
    void Row(const char* label);
    void EndProperties();
}
