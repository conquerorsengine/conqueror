#pragma once

#include "Core/Base/Base.h"

#include <string>

// Cubemap asset (.cqcubemap, Unity Create > Legacy > Cubemap): six face textures (+X -X +Y -Y +Z -Z) or a panorama
// (equirectangular HDR / LDR). Cubemap::CreateFromEquirectangular accepts this file too: the Skybox (Lighting window,
// Camera Skybox, SetSkybox) works with .cqcubemap; the scene file stores this path.
namespace Conqueror
{
    struct CubemapAssetData
    {
        enum class SourceKind : int { Faces = 0, Panorama };
        SourceKind Source = SourceKind::Faces;
        std::string Faces[6];      // project-relative; order +X -X +Y -Y +Z -Z
        std::string Panorama;
        int Resolution = 512;      // face size converted from the panorama
    };

    namespace CubemapAssets
    {
        inline constexpr const char* Extension = ".cqcubemap";
        CQ_API bool IsAsset(const std::string& path);
        CQ_API bool Load(const std::string& path, CubemapAssetData& out, std::string* error = nullptr);
        CQ_API bool Save(const std::string& path, const CubemapAssetData& data);
        CQ_API const char* FaceName(int face);   // "+X (Right)" ...
    }
}
