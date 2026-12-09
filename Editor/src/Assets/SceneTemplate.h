#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Conqueror::Editor::SceneTemplates
{
    // Scene template asset (.cqscenetemplate): new scenes start as a copy of this scene. The File >
    // New Scene window lists all templates in the project along with the built-in ones.
    struct SceneTemplate
    {
        std::string Name;
        std::string Description;
        std::string ScenePath;       // project-relative (Assets/...)
        std::string ThumbnailPath;   // project-relative PNG (empty = none)
        bool Pinned = false;         // at the top in the New Scene window
    };

    constexpr const char* Extension = ".cqscenetemplate";

    bool Load(const std::filesystem::path& path, SceneTemplate& out);
    bool Save(const std::filesystem::path& path, const SceneTemplate& t);
    // All template files in the project (pinned ones first, then by name)
    std::vector<std::filesystem::path> FindAll();
    // Project-relative / absolute path
    std::filesystem::path Resolve(const std::string& projectRelative);
    std::string ToProjectRelative(const std::filesystem::path& absolute);

    // Snapshot button: a function writing the Game / Scene view to a PNG (bound by EditorLayer)
    void SetSnapshotProvider(std::function<bool(const std::filesystem::path&)> provider);
    // Inspector (while the file is selected)
    void DrawInspector(const std::string& path);
}
