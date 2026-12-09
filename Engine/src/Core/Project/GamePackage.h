#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// A portable game package (.cqspace): a single file like LÖVE .love / Java .jar / Godot .pck; the engine's player (ConquerorsRuntime)
// opens it on every platform. The container is the AssetBundle format (Core/Assets/AssetBundle.h: the "CQAB" header, a file table, zstd +
// CRC32 per file); inside are the project file (.cqproj), Assets/, Packages/ and, as the last entry, the "cqspace.yaml" manifest. The
// engine resources (shaders, fonts, engine textures) are not in the package: the player brings them, so the package wants at least the
// engine version that made it. An opened package is extracted into a cache folder once (the same content hash = the same folder) and
// loaded from there like a normal project.
namespace Conqueror::GamePackage
{
    constexpr const char* Extension = ".cqspace";
    constexpr const char* ManifestName = "cqspace.yaml";
    constexpr const char* MimeType = "application/x-cqspace";
    constexpr int FormatVersion = 1;

    struct Manifest
    {
        int Format = FormatVersion;            // package format version
        std::string Name;                      // the game's name (Product Name)
        std::string Version;                   // the game's version
        std::string Company;
        std::string EngineVersion;             // the lowest engine version needed (the version of the editor that made the package)
        std::string CreatedBy;                 // "Conqueror Engine 0.575.3"
        std::string ProjectFile;               // the .cqproj in the package
        std::string StartScene;                // project-relative
        std::vector<std::string> Scenes;
        std::vector<std::string> ScriptLanguages;   // the scripting languages used: "cqs", "luaq", "graph", "stategraph", "py", "cs", "java"
        std::vector<std::string> Features;          // the engine features needed: "python", "dotnet", "java", "openxr"
        std::string BuildId;                   // content hash (16 hex): the cache key of the extracted copy
        std::string Created;                   // "2026-11-16 12:00:00"
        bool Development = false;
        uint64_t Files = 0;                    // the number of content files (manifest excluded)
        uint64_t Size = 0;                     // the total unpacked size of the content
    };

    CQ_API std::string SerializeManifest(const Manifest& manifest);
    CQ_API bool ParseManifest(const std::string& text, Manifest& manifest, std::string* error = nullptr);

    // Writes the package. files: (project-relative path, source file), generated: (project-relative path, contents) — e.g. the .cqproj
    // written for the build. The manifest is added as the last entry; BuildId / Files / Size are filled here. progress: (done, total),
    // false = cancel.
    CQ_API bool Write(const std::string& packageFile, Manifest manifest, const std::vector<std::pair<std::string, std::string>>& files,
                      const std::vector<std::pair<std::string, std::string>>& generated, std::string* error = nullptr,
                      const std::function<bool(size_t, size_t)>& progress = {}, Manifest* written = nullptr);
    CQ_API bool ReadManifest(const std::string& packageFile, Manifest& manifest, std::string* error = nullptr);
    // A single file in the package (e.g. the .cqproj: the window size, title and graphics API are read
    // before the player opens)
    CQ_API bool ReadFile(const std::string& packageFile, const std::string& path, std::string& data, std::string* error = nullptr);

    // Comparison of "0.575.3" and "0.577.3": -1, 0, 1 (missing parts 0)
    CQ_API int CompareVersions(const std::string& a, const std::string& b);
    // Can this player open the package: the format version, engine version, known features. false: reason is the text shown to
    // the user
    CQ_API bool CheckCompatible(const Manifest& manifest, std::string& reason);
    // Are the runtimes of the scripting languages and features in this player (are the Python / .NET SDK / JDK installed). Called after
    // the project is activated (after the script runtimes are set up)
    CQ_API bool CheckFeaturesAvailable(const Manifest& manifest, std::string& reason);
    // Scripting languages compiled to machine code (C++, C, Rust, Zig): built separately for every platform, they
    // cannot run in a package
    CQ_API bool IsNativeLanguage(const std::string& languageId);
    // The feature of a scripting language that needs software installed on the player's computer ("py" -> "python", "cs" -> "dotnet",
    // "java" -> "java"), otherwise ""
    CQ_API std::string FeatureForLanguage(const std::string& languageId);

    // Cache root: <XDG_CACHE_HOME | ~/.cache | ~/Library/Caches | %LOCALAPPDATA%>/ConquerorEngine/Games
    // Is the path a .cqspace package (by extension, case-insensitive)
    CQ_API bool IsPackagePath(const std::string& path);
    // The folders searched for .cqspace on the player's start screen: the player's folder (and Games/), ~/Games,
    // Downloads
    CQ_API std::vector<std::filesystem::path> GameFolders();
    CQ_API std::filesystem::path CacheRoot();
    // The extracted copy's folder: <cache root>/<name>-<BuildId>
    CQ_API std::filesystem::path CacheDirectory(const Manifest& manifest);
    // Opens: manifest + compatibility + (on the first open) extraction into the cache. projectDir: the extracted project folder. progress:
    // 0..1 (extraction), false = cancel
    CQ_API bool Open(const std::string& packageFile, Manifest& manifest, std::filesystem::path& projectDir, std::string& error,
                     const std::function<bool(float)>& progress = {});

    // Recently opened games (the player's start screen): <user data folder>/ConquerorEngine/Player/recent_games.yaml
    struct RecentGame
    {
        std::string Path;
        std::string Name;
        std::string Version;
        int64_t LastOpened = 0;     // Unix time
    };
    CQ_API std::vector<RecentGame> LoadRecent();
    CQ_API void AddRecent(const std::string& packageFile, const Manifest& manifest);
    CQ_API void RemoveRecent(const std::string& packageFile);

    // A request from the platform layers (iOS document open ...) to the running player to open a package; the player's start
    // screen takes it every frame
    CQ_API void RequestOpen(const std::string& packageFile);
    CQ_API bool TakeOpenRequest(std::string& packageFile);
}
