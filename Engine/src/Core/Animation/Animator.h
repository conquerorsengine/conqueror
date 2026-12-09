#pragma once

#include "AnimationClip.h"
#include "Skeleton.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vector>

namespace Conqueror
{
    // Local transform of a single node
    struct BonePose
    {
        glm::vec3 Translation{ 0.0f };
        glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 Scale{ 1.0f };
    };

    // Node poses in Skeleton::FlatNodes order
    using Pose = std::vector<BonePose>;

    class CQ_API Animator
    {
    public:
        static const std::vector<FlatAnimNode>& Flatten(const Skeleton& skeleton);

        static void BindPose(const Skeleton& skeleton, Pose& out);
        // loop=false: stays on the last frame at the end (does not wrap around)
        static void SamplePose(const Skeleton& skeleton, const AnimationClip& clip, float timeSeconds, bool loop, Pose& out);
        // out = lerp/slerp(a, b, t); out may be the same as a or b
        static void BlendPoses(const Pose& a, const Pose& b, float t, Pose& out);
        // Weighted sum (blend tree): Begin -> Add... -> Normalize
        static void BeginAccumulate(size_t nodeCount, Pose& accumulator);
        static void AccumulatePose(const Pose& pose, float weight, Pose& accumulator);
        static void NormalizeAccumulated(Pose& accumulator, float totalWeight, const Pose& fallback);
        // base += (additive - reference) * weight
        static void ApplyAdditive(Pose& base, const Pose& additive, const Pose& reference, float weight);
        // GPU skinning matrices from the pose
        static void PoseToSkinning(const Skeleton& skeleton, const Pose& pose, std::vector<glm::mat4>& outMatrices);
        // The pose's blend shape weights (Skeleton::MorphNames order; empty if there are no
        // channels)
        static void PoseMorphWeights(const Skeleton& skeleton, const Pose& pose, std::vector<float>& outWeights);

        // Old API: a single clip, looping
        static void ComputeBoneMatrices(const Skeleton& skeleton, const AnimationClip& clip, float timeSeconds,
            std::vector<glm::mat4>& outMatrices);
    };
}
