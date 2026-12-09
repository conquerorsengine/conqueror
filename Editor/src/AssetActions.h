#pragma once

#include "Scene/Entity.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <string>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::Editor::AssetActions
{
    // Can an asset dragged from the Content Browser be dropped into the scene (prefab, model, texture,
    // sound, script)
    bool CanSpawn(const std::string& path);
    // Place the asset in the scene: a prefab instance, a model, a sprite, an audio source; a script is
    // added to the target entity. parent: the parent (the target for a script). worldPosition: the world
    // position for a root (the default if none). spriteSlice: a slice of the image (Content Browser >
    // arrow); the whole image if empty
    Entity SpawnFromAsset(Scene* scene, const std::string& path, Entity parent = {}, const glm::vec3* worldPosition = nullptr, const std::string& spriteSlice = {});
    // If an image is used as a sprite for the first time its import type becomes Sprite (no mipmaps, no blur); an image with
    // settings is not touched
    void EnsureSpriteImport(const std::string& path);
    // Assets applied to an entity (no new entity is created): .cqmat -> the Mesh Renderer material, .cqphysmat -> the
    // collider
    bool IsAppliedToEntity(const std::string& path);
    bool ApplyToEntity(Entity entity, const std::string& path);
    // If the script only defines a Data Asset class it is not added to the entity: Unity's "Can't add script" window is shown,
    // returns true
    bool RefuseDataScript(const std::string& scriptPath);
    // Adds a collider matching the shape to a 3D primitive created from the menu (as in Unity): Box for a cube, Sphere for a sphere, Mesh
    // for a plane; Convex Mesh for a cylinder (in our cylinder the height = the diameter: a Capsule would be a full sphere, objects on top
    // would roll)
    void AddPrimitiveCollider(Entity entity);
    // Save the subtree into the folder as a prefab (a unique name); the source entity becomes an instance. Returns the
    // path written (error: empty)
    std::filesystem::path CreatePrefab(Entity root, const std::filesystem::path& directory);
}
