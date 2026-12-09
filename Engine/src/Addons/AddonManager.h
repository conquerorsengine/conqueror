#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <vector>

// Addon (extension) system: a folder + an addon.yaml manifest.
//   Catalog   : <engine>/Resources/Addons/<folder>   (comes with the engine, can be installed into a project)
//   Installed : <project>/Packages/<folder>          (part of the project, goes into version control)
// An addon can provide: an editor script (menu items, ADDONS tab buttons, custom panels),
// game script components (Add Component > Addons) and prefabs that can be added to the scene.
namespace Conqueror
{
    struct AddonInsertItem
    {
        std::string Name;
        std::string Icon = "cube";       // Font Awesome name
        std::string Prefab;               // relative to the addon folder
        std::string Tooltip;
    };

    struct AddonManifest
    {
        std::string Id;                   // "conqueror.quick-tools"
        std::string Name;
        std::string Version = "1.0.0";
        std::string Author;
        std::string Description;
        std::string Category = "Tools";
        std::string Icon = "puzzle-piece";
        std::string EditorScript;         // relative to the addon folder (e.g. "Editor/QuickTools.cqs")
        std::vector<std::string> Components;   // game scripts (relative to the addon folder)
        std::vector<AddonInsertItem> Inserts;
        std::vector<std::string> Tags;
        std::vector<std::string> Dependencies;   // addon IDs installed first when installing
        std::filesystem::path Directory;
        bool BuiltIn = false;             // from the engine catalog
        bool Installed = false;           // in the project's Packages folder
    };

    class CQ_API AddonManager
    {
    public:
        // Rescan the catalog and the addons installed in the project (Version increases)
        static void Refresh();
        static const std::vector<AddonManifest>& GetInstalled();
        static const std::vector<AddonManifest>& GetCatalog();
        static const AddonManifest* FindInstalled(const std::string& id);
        static const AddonManifest* FindInCatalog(const std::string& id);

        static bool IsEnabled(const std::string& id);
        static void SetEnabled(const std::string& id, bool enabled);

        // Copy from the catalog into the project / remove from the project
        static bool Install(const std::string& catalogId, std::string* error = nullptr);
        static bool Uninstall(const std::string& id, std::string* error = nullptr);
        // 387: installing from the catalog into another project (without opening the editor, the Launcher's Addons page) and the
        // addon IDs installed in that project. Dependencies are installed too; if marked off in the project's addons.yaml they are
        // turned on. If the target is the open project the lists are refreshed
        static bool InstallInto(const std::filesystem::path& projectDir, const std::string& catalogId, std::string* error = nullptr);
        static std::vector<std::string> InstalledIdsIn(const std::filesystem::path& projectDir);
        // Create a template addon under Packages (manifest + a sample editor script); returns the created
        // ID
        static bool CreateNew(const std::string& name, std::string* outId, std::string* error = nullptr);

        static bool LoadManifest(const std::filesystem::path& manifestFile, AddonManifest& out, std::string* error = nullptr);
        static std::filesystem::path GetPackagesDirectory();
        static std::filesystem::path GetCatalogDirectory();
        // Increases on any change (the editor reloads the addons)
        static uint32_t GetVersion();
    };
}
