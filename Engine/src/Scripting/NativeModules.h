#pragma once

#include "Core/Assets/SimpleAsset.h"
#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <vector>

// Native Script Module (.cqmodule, the counterpart of Unity's Assembly Definition): the C / C++ scripts in the file's
// folder are compiled with that module's definitions, references and platform constraints. If the module is excluded,
// its scripts do not go into the build.
namespace Conqueror::NativeModules
{
    struct Module
    {
        std::string Name;
        std::filesystem::path Folder;
        std::string Text;                   // file contents (recompiled when they change)
        SimpleAssets::Data Data;
        bool Active = true;
        std::string Why;                    // why it was excluded
    };

    // The modules in the project, with the references and platform / define constraints resolved
    CQ_API std::vector<Module> Resolve();
    CQ_API std::string Fingerprint(const std::vector<Module>& modules);
    // The nearest module containing the source (nullptr if none)
    CQ_API const Module* ForSource(const std::vector<Module>& modules, const std::filesystem::path& source);
    // This module's compiler flag arguments (-D, -I) passed directly without a shell
    CQ_API std::vector<std::string> CompilerFlagArgs(const Module& module);
    // Units to compile: sources without a module as they are, those with a module wrapped with its definitions,
    // excluded ones removed
    CQ_API std::vector<std::filesystem::path> ApplyModules(const std::vector<Module>& modules, const std::vector<std::filesystem::path>& sources,
                                                           const std::filesystem::path& outDir, const std::string& extension,
                                                           std::vector<std::filesystem::path>& includes);
}
