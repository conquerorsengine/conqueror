#pragma once

#include "Core/Project/Project.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Conqueror::Editor
{
    struct BuildOptions
    {
        std::filesystem::path ProjectDir;
        std::filesystem::path ProjectFile;       // .cqproj
        ProjectConfig Config;                    // the copy at build time
        std::filesystem::path OutputDir;         // absolute
        std::filesystem::path EngineBinDir;      // the folder of the editor executable (ConquerorsRuntime is here)
        bool BuildRuntimeIfMissing = true;
        bool RunAfterBuild = false;
    };

    struct BuildReport
    {
        bool Success = false;
        std::string Error;
        double Seconds = 0.0;
        size_t Files = 0;
        uint64_t Bytes = 0;
        std::filesystem::path Executable;
        std::vector<std::string> Warnings;
    };

    // Unity "Build" / "Build And Run": produces a playable standalone game folder. Runs on a background thread; the
    // editor reads the progress and the log every frame.
    class BuildPipeline
    {
    public:
        static BuildPipeline& Get();
        ~BuildPipeline();

        bool Start(const BuildOptions& options);
        // Several platforms with one click ("Build All"): in order, each into the OutputDir/<Platform> folder. The result for
        // every platform is in GetAllResults; GetResult is the total (Success if all succeeded).
        bool StartAll(const BuildOptions& base, const std::vector<std::string>& platforms);
        std::vector<std::pair<std::string, BuildReport>> GetAllResults() const;
        bool IsRunning() const { return m_Running.load(); }
        void Cancel() { m_Cancel = true; }

        float GetProgress() const { return m_Progress.load(); }
        std::string GetStep() const;
        std::vector<std::string> GetLog() const;
        bool HasResult() const { return m_HasResult.load(); }
        BuildReport GetResult() const;

        // A synchronous build (automation / command line)
        static BuildReport Run(const BuildOptions& options, const std::function<void(float, const std::string&)>& progress,
                               const std::function<void(const std::string&)>& log, const std::atomic<bool>* cancel = nullptr);

        // The name of the platform this machine can build ("Linux", "Windows", "macOS")
        static std::string HostPlatform();

        // Target platforms (no consoles): Project Settings and Build Settings use the same list
        struct PlatformInfo
        {
            const char* Name;      // TargetPlatform value
            const char* Icon;
            const char* Status;    // how / where it is built, short
        };
        static const std::vector<PlatformInfo>& Platforms();
        // Can it be built with the editor's Build button (the running PC's platform or Android / Android
        // Automotive)
        static bool CanBuild(const std::string& platform);
        // A package / bundle ID suggestion: com.<company>.<product> (lower case, digits, _; conqueror if
        // the company is empty)
        static std::string DefaultIdentifier(const ProjectConfig& config);
        // Finds the engine source root next to the editor binary (Resources/ and
        // Engine/src/Shaders)
        static std::filesystem::path FindEngineRoot(const std::filesystem::path& binDir);
        // Starts the built game as a separate process (.cqspace: with ConquerorsRuntime next to the
        // editor)
        static bool Launch(const std::filesystem::path& executable, std::string* error = nullptr);

        // A portable game package (.cqspace): a single file, the engine's player opens it on every platform
        // (Builds/<Game>.cqspace)
        static constexpr const char* PortablePlatform = "Portable Game (.cqspace)";
        static bool IsPortable(const std::string& platform) { return platform == PortablePlatform; }
        // The path of the package: <output folder>/<product name>.cqspace
        static std::filesystem::path PortablePackagePath(const std::filesystem::path& outputDir, const ProjectConfig& config);
        // Scripts that cannot go into the portable package: languages compiled to machine code (C++, C, Rust, Zig) — the
        // project-relative path + the language name
        struct PortableBlocker
        {
            std::string Path;
            std::string Language;
        };
        static std::vector<PortableBlocker> FindPortableBlockers(const std::filesystem::path& projectDir);

    private:
        BuildPipeline() = default;

        std::thread m_Thread;
        std::vector<std::pair<std::string, BuildReport>> m_AllResults;
        std::atomic<bool> m_Running{ false };
        std::atomic<bool> m_Cancel{ false };
        std::atomic<bool> m_HasResult{ false };
        std::atomic<float> m_Progress{ 0.0f };
        mutable std::mutex m_Mutex;
        std::string m_Step;
        std::vector<std::string> m_Log;
        BuildReport m_Result;
    };
}
