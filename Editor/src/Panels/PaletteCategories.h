#pragma once

#include <functional>
#include <string>
#include <vector>

// Universal Palette (199): the old Tile Palette panel is now "Palette"; the buttons on top are UI | Blueprint | Shader | Tiles. Each
// category adds items to its own editor (a UI element or the user's UI prefab to the UI Editor, a node to a visual script, a node to
// Shader Graph, Tiles = the old tile palette); a button is dimmed while its editor is not open. Palette switches by itself to the editor
// being worked in. Search, favourites, recents, list / large tile view and a Library | User Created filter (Unity Library "Project",
// Unreal "User Created").
namespace Conqueror::Editor::Palette
{
    enum Category : int { UI = 0, Blueprint, Shader, Tiles, Count };

    struct Hooks
    {
        std::function<bool()> UIEditorOpen, BlueprintOpen, ShaderOpen;
        std::function<void(const std::string&)> AddUI;              // "Button" ya da "prefab:Assets/UI/HealthBar.cqprefab"
        std::function<void(const std::string&)> AddBlueprintNode;   // NodeDef::Id
        std::function<void(int)> AddShaderNode;                     // ShaderGraphNodeType
    };
    Hooks& GetHooks();

    int GetCategory();
    void SetCategory(int category);
    // Changes the category by the focused editor (every frame)
    void FollowFocus();
    // The buttons on top of the panel; true if Tiles is selected (the tile palette draws its own content), otherwise
    // draws the category
    bool DrawCategoryBar();
    void DrawCategory();

    // UI elements (Library) and the user's UI prefabs (User Created)
    std::vector<std::string> LibraryUIItems();
    std::vector<std::string> UserUIItems(bool rescan = false);
    void NoteUsed(const std::string& item);
}
