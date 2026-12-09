#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror
{
    struct AnimSceneNode
    {
        std::string Name;
        /// The bind components extracted from Assimp's node matrix (aiMatrix Constructor) - the same TRS order as the
        /// animation interpolation
        glm::vec3 BindPosition{ 0.f };
        glm::quat BindRotation{ 1.f, 0.f, 0.f, 0.f };
        glm::vec3 BindScale{ 1.f, 1.f, 1.f };
        glm::mat4 LocalBindTransform{ 1.f };
        std::vector<std::unique_ptr<AnimSceneNode>> Children;
    };

    struct SkeletonBone
    {
        std::string Name;
        int32_t ParentIndex = -1;
        glm::mat4 OffsetMatrix{ 1.f };
    };

    // A flat (parent first) list of the animation node tree: for pose sampling / blending
    struct FlatAnimNode
    {
        const AnimSceneNode* Node = nullptr;
        int32_t Parent = -1;
        int32_t BoneIndex = -1;
    };

    class CQ_API Skeleton
    {
    public:
        // Built from RootAnimNode on first use (Animator::Flatten)
        mutable std::vector<FlatAnimNode> FlatNodes;

        glm::mat4 GlobalInverseRoot{ 1.f };
        std::vector<SkeletonBone> Bones;
        std::unordered_map<std::string, uint32_t> BoneNameToIndex;
        std::unique_ptr<AnimSceneNode> RootAnimNode;
        // Blend shape (morph target) channels: the union of the names in all the model's meshes. The pose's elements after FlatNodes
        // are these channels' weights (Translation.x): clip sampling, blending, layers and additive poses carry the weights too.
        std::vector<std::string> MorphNames;

        uint32_t GetBoneCount() const { return static_cast<uint32_t>(Bones.size()); }
    };
}
