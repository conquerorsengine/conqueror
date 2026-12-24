#pragma once

#include "Core/Base/Base.h"

#include <memory>
#include <string>

namespace Conqueror
{
    class Material;

    // Material asset (Unity .mat / Unreal Material): the base colour and textures, metallic / roughness, normal,
    // emission, render mode and Shader Graph in a single .cqmat file. The Mesh Renderer refers only to this file;
    // all objects using the same file share a single material object (all update when it changes).
    namespace MaterialAsset
    {
        constexpr const char* Extension = ".cqmat";

        CQ_API bool IsMaterialFile(const std::string& path);
        // Cached load: the same object for the same file (nullptr if not found)
        CQ_API std::shared_ptr<Material> Load(const std::string& path);
        // Write to disk; the object becomes this path's cache entry
        CQ_API bool Save(const std::shared_ptr<Material>& material, const std::string& path);
        // A new material file (optionally a copy of a material); the created object
        CQ_API std::shared_ptr<Material> Create(const std::string& path, const Material* from = nullptr);
        // The material's file (empty if not in the cache)
        CQ_API std::string PathOf(const Material* material);
        // Reloads the material files changed on disk in place (the editor calls it); the number
        // changed
        CQ_API int CheckFileChanges(int slice = 0, int slices = 1);   // only the files of one slice, as Texture2D::CheckFileChanges

        // The file was moved / renamed: the cache key and the variants' parent path are updated
        CQ_API void OnFileMoved(const std::string& from, const std::string& to);

        // The read-only package that comes with the engine (Packages/Core): the default material of new 3D objects. The checker
        // pattern is stuck to the object (goes with the object when moved / rotated, as in Unity), the squares stay 1 m at any
        // scale too (a metre projection in object space)
        CQ_API const std::string& DefaultGridPath();
        CQ_API std::shared_ptr<Material> DefaultGrid();
        // A checker fixed to the world (Unreal WorldGridMaterial): the default of old scenes; objects without a material / in
        // the old format are loaded with it, their look does not change
        CQ_API const std::string& DefaultGridWorldPath();
        CQ_API std::shared_ptr<Material> DefaultGridWorld();
        // Files in the engine resources (Packages) cannot be edited
        CQ_API bool IsReadOnly(const std::string& path);

        // YAML text (a material embedded in a scene and a file use the same format)
        CQ_API std::string ToYaml(const Material& material);
        CQ_API bool FromYaml(const std::string& text, Material& material, std::string* error = nullptr);
    }
}
