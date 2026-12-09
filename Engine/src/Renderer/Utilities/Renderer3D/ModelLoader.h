#pragma once

#include "Core/Base/Base.h"
#include "Mesh.h"
#include "SkinnedMesh.h"
#include "Material.h"
#include "Core/Animation/Skeleton.h"
#include "Core/Animation/AnimationClip.h"

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

namespace Conqueror
{
    struct Model
    {
        std::vector<std::shared_ptr<Mesh>> Meshes;
        std::vector<std::shared_ptr<SkinnedMesh>> SkinnedMeshes;
        std::vector<std::shared_ptr<Material>> Materials;
        std::string Directory;

        bool IsSkinned = false;
        std::shared_ptr<Skeleton> SkeletonData;
        std::vector<std::shared_ptr<AnimationClip>> Animations;
    };

    class CQ_API ModelLoader
    {
    public:
        static std::shared_ptr<Model> Load(const std::string& path);
        static void ClearCache() { s_Cache.clear(); }
        // Reimport: the file is read from disk again on the next Load
        static void Invalidate(const std::string& path) { s_Cache.erase(path); }

        // Unity "Extract Materials" / "Extract Material SubAsset": the embedded textures are written to files, every material
        // to a .cqmat; the model import setting (<model>.meta, ModelImport > MaterialRemap) makes the model use these .cqmats
        // from then on (all instances; when a .cqmat is edited the model changes too). The created files are added to
        // created.
        static bool ExtractMaterials(const std::string& path, const std::string& outDirectory, std::vector<std::string>& created,
                                     std::string* error = nullptr);
        // Material names in the model (in file order, without repeats)
        static std::vector<std::string> MaterialNames(const std::string& path);
        // Material mapping (<model>.meta): name -> project-relative .cqmat path; an empty path
        // removes the mapping
        static std::vector<std::pair<std::string, std::string>> ReadMaterialRemap(const std::string& path);
        static bool WriteMaterialRemap(const std::string& path, const std::vector<std::pair<std::string, std::string>>& remap);

    private:
        // parentTransform: the node transforms (except the root) are applied to static meshes (e.g. wheels in separate
        // nodes in glTF)
        static void ProcessNode(void* node, const void* scene, std::shared_ptr<Model> model, const glm::mat4& parentTransform, bool isRoot);
        static std::shared_ptr<Mesh> ProcessStaticMesh(void* mesh, const void* scene, const glm::mat4& transform);
        // rigidBone: a boneless (blend shapes only) mesh, all its vertices are bound to this node bone (node animation works
        // too)
        static std::shared_ptr<SkinnedMesh> ProcessSkinnedMesh(void* mesh, std::shared_ptr<Model> model, const std::string& rigidBone = "");
        static std::shared_ptr<Material> ProcessMaterial(void* material, const void* scene, const std::string& directory);

        static inline std::unordered_map<std::string, std::weak_ptr<Model>> s_Cache;
    };
}
