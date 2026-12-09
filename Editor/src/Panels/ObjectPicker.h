#pragma once

#include <functional>
#include <string>
#include <vector>

#include <imgui.h>

namespace Conqueror::Editor::ObjectPicker
{
    // Unity Object Picker (the "Select Sprite" window): search, Assets / Packages / Scene tabs, a thumbnail
    // grid, a size slider, None. A click selects (the slot updates at once), a double click selects and closes.
    //
    // Usage (slot code):
    //   if (ImGui::Button("◎")) ObjectPicker::Open(ImGui::GetID("pick"), "Material", { ".cqmat" }, current);
    //   std::string picked; if (ObjectPicker::Consume(ImGui::GetID("pick"), picked)) current = picked; // "" = None
    void Open(ImGuiID owner, const std::string& typeName, const std::vector<std::string>& extensions, const std::string& current);
    bool Consume(ImGuiID owner, std::string& picked);
    bool IsOpenFor(ImGuiID owner);
    // The window is open or its selection has not been taken by the slot yet (the Inspector keeps the undo
    // record open until then)
    bool IsBusy();

    // Draw the window (EditorLayer, every frame)
    void Draw();

    // The "Scene" tab: the files the open scene uses (bound by EditorLayer)
    void SetSceneProvider(std::function<std::vector<std::string>()> provider);

    // Common extension sets
    const std::vector<std::string>& ImageExtensions();
    const std::vector<std::string>& ModelExtensions();
    const std::vector<std::string>& AudioExtensions();
    const std::vector<std::string>& FontExtensions();
    // "*.png;*.jpg" / ".png;.jpg" -> { ".png", ".jpg" } (empty = every file)
    std::vector<std::string> ParseFilter(const std::string& filter);
    // The type name by the extensions ("Texture", "Material", "Audio Clip" ...)
    std::string TypeNameFor(const std::vector<std::string>& extensions);

    // The ◎ button next to a Unity object field: opens the window when clicked, true when a selection is made
    // (picked "" = None). The picker button (the circle-dot in Unity): square, the icon exactly centred by its
    // visible bounds. label: "##id"
    bool IconButton(const char* label);
    bool Button(const char* id, const std::string& typeName, const std::vector<std::string>& extensions, const std::string& current,
                std::string& picked);
}
