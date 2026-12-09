#pragma once

#include <unordered_map>

#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include <filesystem>
#include <string>

namespace Conqueror
{
    // Prefab (.cqprefab): the on-disk template of an entity subtree (Unity Prefab). The file is stored as a
    // single-root scene in the SceneSerializer format. Instantiation is done from a cached template scene
    // (reloaded when the file changes); the root keeps its source in PrefabInstanceComponent.
    class CQ_API PrefabSerializer
    {
    public:
        static constexpr const char* Extension = ".cqprefab";

        // Write the subtree into the prefab file (the root position is kept)
        // keepIDs: the elements' current IDs are written into the file (UI Widget; for prefabs a new ID on every save)
        static bool Serialize(Entity root, const std::filesystem::path& filepath, bool keepIDs = false);
        // Instantiate the prefab into the scene; under parent if given. Returns the root entity
        // (empty on failure)
        static Entity Deserialize(const std::shared_ptr<Scene>& scene, const std::filesystem::path& filepath, Entity parent = {});
        // outUuidMap: the ID in the file -> the ID in the scene (if asked). keepFileIDs: the elements get their IDs from the file (if
        // that ID is free in the scene; UI Widget: other entities in the scene may refer to them by ID)
        static Entity Instantiate(Scene& scene, const std::string& path, Entity parent = {}, std::unordered_map<uint64_t, uint64_t>* outUuidMap = nullptr,
                                  bool keepFileIDs = false);

        // Write the instance back into its source (Apply) / recreate it from the source (Revert; position,
        // parent and name are kept)
        static bool ApplyInstance(Entity instanceRoot);
        // Does the instance have changes against the prefab (Unity Overrides: the root's position,
        // rotation and name do not count)
        static bool HasOverrides(Entity instanceRoot);
        static Entity RevertInstance(Entity instanceRoot);
        // The instance's source prefab path (empty if not an instance); the nearest prefab root
        static std::string GetPrefabPath(Entity entity);
        static Entity FindInstanceRoot(Entity entity);

        static bool IsPrefabPath(const std::string& path);

        // Prefab Variant (Unity): a prefab derived from a base that stores only the differences. When the base changes
        // the variant changes too; Apply on a variant instance writes only the differences. A variant's base may be a
        // variant too.
        static bool CreateVariant(const std::filesystem::path& basePath, const std::filesystem::path& variantPath);
        static bool IsVariant(const std::filesystem::path& path);
        static std::string GetVariantBase(const std::filesystem::path& path);   // project-relative (empty if not a variant)
        // Project-relative path -> absolute (as is if not found)
        static std::filesystem::path Resolve(const std::string& path);
        // Absolute path -> project-relative (absolute if outside the project)
        static std::string ToProjectPath(const std::filesystem::path& path);
        static void ClearCache();
        // Load the prefab into the cache without instantiating (Resource Preloader): the first
        // Instantiate does not hitch
        static bool Preload(const std::string& path);
    };
}
