#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Conqueror::Editor::AssetBundleBuilder
{
    // Unity AssetBundle assignments (the "AssetBundle" field at the bottom of the Inspector): in AssetBundles.yaml at the project root
    // (project-relative path -> bundle name). A name given to a folder passes to all files in it; a file's own name comes before its
    // folder's.
    std::string GetBundleName(const std::string& assetPath);      // from itself or a parent folder
    std::string GetAssignedName(const std::string& assetPath);    // only the one given to itself
    void SetBundleName(const std::string& assetPath, const std::string& bundle);   // "" removes it
    std::vector<std::string> GetAllBundleNames();
    // The bundle's explicitly assigned files (folder contents included, project-relative)
    std::vector<std::string> GetAssetsInBundle(const std::string& bundle);
    // To leave the assets assigned to bundles out of the game build
    bool IsInAnyBundle(const std::string& relativePath);

    using DependencyFn = std::function<std::vector<std::filesystem::path>(const std::filesystem::path&)>;
    struct Result
    {
        bool Ok = false;
        int Bundles = 0;
        int Files = 0;
        std::string OutputDir;
        std::string Error;
    };
    // Build AssetBundles: <project>/AssetBundles/<platform>/<name>.cqbundle + <platform>.manifest. Dependencies not assigned to
    // another bundle join the bundle (the implicit inclusion in Unity), those in other bundles are written into the manifest as
    // bundle dependencies
    Result Build(const std::string& platform, const DependencyFn& dependencies);
}
