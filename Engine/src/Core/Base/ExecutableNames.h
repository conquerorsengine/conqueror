#pragma once

#include <filesystem>
#include <string>
#include <system_error>

namespace Conqueror::ExecutableNames
{
    // 395: çalıştırılabilir dosyalar "Conqueror's" adıyla (ConquerorsEngine, ConquerorsLauncher, ConquerorsRuntime). Eski sürümlerin kurulumları ve
    // indirilen platform modülleri eski adları (ConquerorEngine ...) taşır: arama önce yeni, sonra eski adla yapılır
    inline constexpr const char* Editor = "ConquerorsEngine";
    inline constexpr const char* EditorLegacy = "ConquerorEngine";
    inline constexpr const char* Launcher = "ConquerorsLauncher";
    inline constexpr const char* LauncherLegacy = "ConquerorLauncher";
    inline constexpr const char* Runtime = "ConquerorsRuntime";
    inline constexpr const char* RuntimeLegacy = "ConquerorRuntime";

    inline std::string WithSuffix(const char* name, bool windows) { return std::string(name) + (windows ? ".exe" : ""); }

    // dir içinde yeni ya da eski adlı dosya; ikisi de yoksa yeni adlı yol (hata iletisi / oluşturulacak dosya için)
    inline std::filesystem::path Find(const std::filesystem::path& dir, const char* name, const char* legacy, bool windows)
    {
        std::error_code ec;
        const std::filesystem::path current = dir / WithSuffix(name, windows);
        if (std::filesystem::exists(current, ec))
            return current;
        const std::filesystem::path old = dir / WithSuffix(legacy, windows);
        if (std::filesystem::exists(old, ec))
            return old;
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
