#pragma once

#include "Core/Base/Base.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Editor installs and modules (47, the counterpart of the Unity Hub "Installs").
// - The versions come from GitHub Releases: a normal release = Official, a GitHub pre-release = Pre-release, a pre-release tagged "conquerorx" =
//   the ConquerorX channel (the build CI updates on every commit; if installed the engine updates to the latest commit on every start).
// - Every release's "conqueror-release.json" manifest lists the editor archives (per operating system) and the module archives (size, SHA-256).
//   Versions before the first published release cannot be downloaded: they are built from source ("Build it yourself").
// - Modules: platform build support (a prebuilt player: the user installs no toolchain), scripting languages (every language a separate module;
//   the tool it needs - JDK, .NET, a C/C++ compiler ... - is detected and comes with the module if its licence allows) and documentation.
// - The installs are in the user's data folder (changed in the Hub settings or with CQ_INSTALLS_DIR); the list is in installs.yaml in the Hub
//   settings folder. Downloads with curl (it comes ready on Windows 10+, macOS and Linux), the archives are opened with TarExtract.
namespace Conqueror::Installs
{
    enum class Channel : int { Official = 0, PreRelease, ConquerorX, Local };
    CQ_API const char* ChannelName(Channel channel);
    CQ_API Channel ChannelFromName(const std::string& name);

    // A tool a module needs on this computer
    struct Requirement
    {
        std::string Id;            // "jdk", "dotnet", "cpp-compiler", "rust", "android-sdk" ...
        std::string Name;          // "Java Development Kit 17+"
        bool Found = false;
        std::string Detail;        // the path / version found or the missing info
        std::string HowTo;         // how to install it (if missing)
        bool Bundleable = false;   // its licence allows distributing it with the engine: the module archive contains it
        std::string License;       // the tool's licence (info)
    };

    struct ModuleInfo
    {
        std::string Id;            // "android", "java", "cpp" ...
        std::string Name;          // "Android Build Support"
        std::string Category;      // "Platforms", "Languages", "Documentation"
        std::string Description;
        bool BuiltIn = false;      // comes inside the editor (no separate download)
        bool Default = false;      // pre-checked in the Install Editor window
        std::vector<std::string> Requires;   // requirement IDs
        std::vector<std::string> Bundles;    // the requirements that come inside the module archive (those whose licence allows it: JDK, .NET, Zig ...)
        std::vector<std::string> Hosts;      // empty: every operating system; otherwise "linux" / "windows" / "macos"
        // From the release manifest (cannot be downloaded without one)
        std::string Asset, Url, Sha256;
        uint64_t Size = 0, InstalledSize = 0;
    };

    struct Release
    {
        std::string Version;       // "0.575.3"
        std::string Tag;           // "v0.575.3" / "conquerorx"
        std::string Title, Date, Notes, Url, Commit;
        Channel Kind = Channel::Official;
        bool HasManifest = false;
        // This operating system's editor archive
        std::string EditorAsset, EditorUrl, EditorSha256;
        uint64_t EditorSize = 0;
        std::string ManifestUrl;
        std::vector<std::pair<std::string, std::string>> Assets;   // the release's files: name, download address
        std::vector<ModuleInfo> Modules;   // the modules in the manifest (merged with the catalog info)
    };

    struct Install
    {
        std::string Version;
        Channel Kind = Channel::Official;
        std::filesystem::path Path;
        std::string Commit;
        std::vector<std::string> Modules;   // installed (downloaded) modules
        bool Located = false;               // added with Locate: the folder is not deleted when removing, only removed from the list
        bool Bundled = false;               // the editor in the Hub's own folder (always in the list)
        std::string InstalledAt;
    };

    // ---- Location and registry
    CQ_API std::filesystem::path DefaultInstallRoot();
    CQ_API std::filesystem::path InstallRoot();                         // CQ_INSTALLS_DIR > SetInstallRoot > default
    CQ_API void SetInstallRoot(const std::filesystem::path& root);
    CQ_API std::vector<Install> LoadInstalls(const std::filesystem::path& configDir);
    CQ_API bool SaveInstalls(const std::filesystem::path& configDir, const std::vector<Install>& installs);
    // Add to / update the registry (replaces if the same version and channel exist); called from
    // threads too
    CQ_API bool RegisterInstall(const std::filesystem::path& configDir, const Install& install);
    CQ_API bool UnregisterInstall(const std::filesystem::path& configDir, const std::filesystem::path& path);
    // Deletes the install folder (only if inside InstallRoot) and removes it from the registry; one added with Locate is
    // only removed from the registry
    CQ_API bool Uninstall(const std::filesystem::path& configDir, const Install& install, std::string& error);

    CQ_API std::string HostOS();       // "linux" / "windows" / "macos" / "freebsd" ...
    CQ_API std::string HostId();       // "linux-x86_64", "windows-x86_64", "macos-universal", "linux-arm64" ...
    CQ_API std::filesystem::path EditorExecutable(const std::filesystem::path& installDir);   // empty if none
    // The modules in the install folder (the Modules/<id>/ folders)
    CQ_API std::vector<std::string> InstalledModules(const std::filesystem::path& installDir);
    // The version of the install folder: "conqueror-install.json" (written by CI) or the editor's
    // --version output
    CQ_API std::string ReadInstallVersion(const std::filesystem::path& installDir, std::string* commit = nullptr, Channel* channel = nullptr);
    // When the editor starts: the tools of the modules in its own install (Modules/<id>/bin) are added to PATH (the packaged JDK,
    // Zig, Rust ...)
    CQ_API void ApplyModuleToolPaths(const std::filesystem::path& installDir);
    // The prebuilt player of a platform module: <install>/Modules/<module>/player/<platform>/ (bin/ConquerorsRuntime or ConquerorRuntime in older versions, lib/);
    // empty if none (Build compiles the player from source)
    // The Hub's settings folder (installs.yaml is here; the editor updates the same list): CQ_HUB_CONFIG_DIR or the user settings
    CQ_API std::filesystem::path HubConfigDirectory();
    // Install root: one level up if the editor's own folder (bin) is given (Modules, Tools, conqueror-install.json
    // are there)
    CQ_API std::filesystem::path InstallRootOf(const std::filesystem::path& dir);
    // Where modules are installed for this editor: <install>/Modules, or the user's own folder when the install is read-only (.deb, .rpm, AppImage)
    CQ_API std::filesystem::path ModulesDir(const std::filesystem::path& installDir);
    CQ_API std::filesystem::path ModuleDir(const std::filesystem::path& installDir, const std::string& id);
    CQ_API std::filesystem::path PrebuiltPlayerDir(const std::filesystem::path& installDir, const std::string& platform);
    CQ_API std::string PlatformModuleId(const std::string& platform);

    // ---- Module catalog and requirements
    CQ_API const std::vector<ModuleInfo>& Catalog();
    CQ_API const ModuleInfo* FindModule(const std::string& id);
    CQ_API bool ModuleAvailableOnHost(const ModuleInfo& module, const std::string& hostOS);
    // Detection (PATH, environment variables, known folders; runs no processes). installDir: for the packaged tools
    CQ_API Requirement CheckRequirement(const std::string& id, const std::filesystem::path& installDir = {});

    // ---- Versions
    CQ_API std::string ReleasesApiUrl();   // CQ_RELEASES_API ya da https://api.github.com/repos/conquerorsengine/conqueror/releases
    CQ_API std::string SourceRepositoryUrl();
    // The GitHub Releases API response (a JSON array); drafts are skipped, the newest first
    CQ_API bool ParseReleases(const std::string& json, std::vector<Release>& out, std::string& error);
    // conqueror-release.json: this operating system's editor archive + the modules
    CQ_API bool ApplyManifest(Release& release, const std::string& manifestJson, std::string& error);
    // "0.575.3" < "0.577.3"; numeric parts, a pre-release suffix at the end ("-rc1") is older
    CQ_API int CompareVersions(const std::string& a, const std::string& b);
    // The first published version (the oldest downloadable); a "Build it yourself" text for the
    // older ones
    CQ_API std::string BuildItYourselfText(const std::string& oldestPublished);

    // ---- Network (curl): download text / download a file (cancellable, progress: bytes
    // downloaded)
    CQ_API bool FetchText(const std::string& url, std::string& out, std::string& error);
    CQ_API bool DownloadFile(const std::string& url, const std::filesystem::path& destination, std::string& error,
                             const std::atomic<bool>* cancel = nullptr, const std::function<void(uint64_t)>& onBytes = {});
    CQ_API std::string FileSha256(const std::filesystem::path& file);

    // ---- Install job (background thread): the editor + the selected modules, or adding modules to an existing install, or a
    // ConquerorX update (the new build is prepared, then replaces the old one; the modules are kept)
    struct JobFile
    {
        std::string Name, Url, Sha256, ModuleId;   // ModuleId empty: the editor archive
        uint64_t Size = 0;
    };
    struct JobRequest
    {
        std::string Version, Commit;
        Channel Kind = Channel::Official;
        std::filesystem::path ConfigDir;
        std::filesystem::path Target;               // install folder
        std::vector<JobFile> Files;
        bool AddToExisting = false;                 // adding modules only (no editor archive)
        bool Replace = false;                       // ConquerorX update: replaces Target
        std::vector<std::string> ExistingModules;   // the old modules to write into the registry (adding modules / an update)
    };
    struct Job
    {
        JobRequest Request;
        std::atomic<bool> Finished{ false };
        std::atomic<bool> Cancel{ false };
        std::atomic<bool> Succeeded{ false };
        std::atomic<float> Progress{ 0.0f };
        mutable std::mutex Mutex;
        std::string Step;    // "Downloading Android Build Support (12/80 MB)"
        std::string Error;

        std::string GetStep() const { std::lock_guard<std::mutex> lock(Mutex); return Step; }
        std::string GetError() const { std::lock_guard<std::mutex> lock(Mutex); return Error; }
    };
    CQ_API std::shared_ptr<Job> StartJob(const JobRequest& request);
    // An install request from a release (editor + modules); false for a release without a manifest / without an editor for this
    // operating system
    CQ_API bool MakeInstallRequest(const Release& release, const std::vector<std::string>& modules, const std::filesystem::path& configDir,
                                   JobRequest& out, std::string& error);
    CQ_API bool MakeAddModulesRequest(const Release& release, const Install& install, const std::vector<std::string>& modules,
                                      const std::filesystem::path& configDir, JobRequest& out, std::string& error);
}
