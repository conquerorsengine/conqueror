#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>

namespace Conqueror
{
    class Scene;

    // The .cpp sources of the Native Script component (ScriptableEntity classes, the engine's C++ API): the engine
    // compiles the source into a shared library itself with the system's C++ compiler; the user does not build a DLL.
    // When the source changes it is recompiled at Play. In a built game the library is loaded from the game's
    // NativeScripts/ folder (no compiler needed).
    namespace NativeScriptCompiler
    {
        struct Result
        {
            bool Success = false;
            bool Rebuilt = false;
            std::filesystem::path Library;
            std::string Log;
        };

        // .cpp / .cc / .cxx
        CQ_API bool IsSource(const std::string& path);
        // The library compiled in the editor:
        // <project>/Library/NativeScripts/lib<name>.so|.dll|.dylib
        CQ_API std::filesystem::path CompiledLibrary(const std::filesystem::path& source);
        // The ready library in a built game: <game>/NativeScripts/lib<name>.so|.dll|.dylib
        CQ_API std::filesystem::path PackagedLibrary(const std::filesystem::path& projectDir, const std::filesystem::path& source);
        // Compiles if the library is missing or older than the source (force: always)
        CQ_API Result Compile(const std::filesystem::path& source, bool force = false);
        // The library to load: the ready one in the game, the compiled one in the editor (compiling
        // if needed)
        CQ_API Result Resolve(const std::filesystem::path& source);
        // At the start of Play: the Native Scripts with .cpp sources in the scene are compiled (if out of date), the module
        // is reloaded, the class is bound
        CQ_API void PrepareScene(Scene& scene);
        // The compiler found (none if empty) and the root of the engine headers
        CQ_API std::string FindCompiler();
        CQ_API std::filesystem::path EngineSourceRoot();
    }
}
