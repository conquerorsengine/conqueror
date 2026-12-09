#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Avatar Mask (.cqmask, Unity Create > Avatar Mask): which bones an animation layer affects.
//  - Human parts (Humanoid): Root, Body, Head, Left / Right Arm, Left / Right Hand (fingers), Left / Right Leg.
//    The part is found from the bone names (UE Mannequin, Mixamo, Blender, Unity naming); helper bones take their parent's
//    part.
//  - Transform list: single bones from a model's skeleton (if empty, only the parts apply).
// Given to the Mask slot of an Animator Controller layer (Unity Layer > Mask): the layer blends only the marked bones.
namespace Conqueror
{
    enum class HumanPart : int { Root = 0, Body, Head, LeftArm, RightArm, LeftHand, RightHand, LeftLeg, RightLeg, Count };

    struct AvatarMask
    {
        bool Parts[(int)HumanPart::Count] = { true, true, true, true, true, true, true, true, true };
        std::string SourceModel;                                    // The model the Transform list is taken from
        std::vector<std::pair<std::string, bool>> Transforms;       // bone name -> included

        bool UsesTransforms() const { return !Transforms.empty(); }
    };

    namespace AvatarMasks
    {
        inline constexpr const char* Extension = ".cqmask";

        CQ_API bool Load(const std::string& path, AvatarMask& out, std::string* error = nullptr);
        CQ_API bool Save(const std::string& path, const AvatarMask& mask);
        // Cached (again when the file changes); nullptr if none
        CQ_API const AvatarMask* Get(const std::string& path);
        CQ_API const char* PartName(HumanPart part);

        // The human part from a bone name (Count if unknown: the parent's is used)
        CQ_API HumanPart ClassifyBone(const std::string& boneName);
        // 0/1 per node for a flattened skeleton: names[i] the bone name, parents[i] the parent index (-1 root)
        CQ_API void BuildNodeMask(const AvatarMask& mask, const std::vector<std::string>& names, const std::vector<int>& parents,
                                  std::vector<uint8_t>& out);
    }
}
