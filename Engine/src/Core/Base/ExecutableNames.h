#pragma once

#include <filesystem>
#include <string>
#include <system_error>

namespace Conqueror::ExecutableNames
{
    // The executables are named in lower case: conquerorsengine, conquerorslauncher, conquerorsruntime (0.58.0). The same folder also holds
    // links with the names of earlier releases (users' shortcuts and scripts keep working): the CamelCase "Conqueror's" names of 0.57.x
    // (ConquerorsEngine ...) and the first names (ConquerorEngine ...). Installations of old versions and downloaded platform modules carry
    // those: the search tries the new name first, then the previous one, then the oldest
    inline constexpr const char* Editor = "conquerorsengine";
    inline constexpr const char* EditorPrevious = "ConquerorsEngine";
    inline constexpr const char* EditorLegacy = "ConquerorEngine";
    inline constexpr const char* Launcher = "conquerorslauncher";
    inline constexpr const char* LauncherPrevious = "ConquerorsLauncher";
    inline constexpr const char* LauncherLegacy = "ConquerorLauncher";
    inline constexpr const char* Runtime = "conquerorsruntime";
    inline constexpr const char* RuntimePrevious = "ConquerorsRuntime";
    inline constexpr const char* RuntimeLegacy = "ConquerorRuntime";

    inline std::string WithSuffix(const char* name, bool windows) { return std::string(name) + (windows ? ".exe" : ""); }

    // the file with the new, the previous or the oldest name in dir; if none exists, the path with the new name (for an error message
    // / a file to create)
    inline std::filesystem::path Find(const std::filesystem::path& dir, const char* name, const char* previous, const char* legacy, bool windows)
    {
        std::error_code ec;
        const std::filesystem::path current = dir / WithSuffix(name, windows);
        if (std::filesystem::exists(current, ec))
            return current;
        for (const char* other : { previous, legacy })
        {
            const std::filesystem::path path = dir / WithSuffix(other, windows);
            if (std::filesystem::exists(path, ec))
                return path;
        }
        return current;
    }

    inline bool HostIsWindows()
    {
#ifdef _WIN32
        return true;
#else
        return false;
#endif
    }
}
