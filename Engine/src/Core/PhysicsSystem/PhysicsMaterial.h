#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    // Physics material (Unity Physic Material / Unreal Physical Material): friction and bounciness in a .cqphysmat
    // file; assigned to a collider's "Material" slot, all objects using the same file behave the same.
    struct PhysicsMaterialAsset
    {
        float Friction = 0.6f;     // 0 = ice, 1 = rubber
        float Bounciness = 0.0f;   // 0 = no bounce, 1 = bounces without losing energy
    };

    namespace PhysicsMaterials
    {
        constexpr const char* Extension = ".cqphysmat";
        // Physics Material 2D (Unity PhysicsMaterial2D): the same fields, for 2D colliders and Rigidbody 2D
        constexpr const char* Extension2D = ".cqphysmat2d";
        CQ_API bool IsFile(const std::string& path);
        CQ_API bool IsFile2D(const std::string& path);
        // Cached; re-read when the file changes. False if not found
        CQ_API bool Load(const std::string& path, PhysicsMaterialAsset& out);
        CQ_API bool Save(const PhysicsMaterialAsset& material, const std::string& path);
    }
}
