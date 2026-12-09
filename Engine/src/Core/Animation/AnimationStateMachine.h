#pragma once

#include "Core/Base/Base.h"
#include "AnimationController.h"
#include "Animator.h"

#include <functional>
#include <memory>
#include <vector>

namespace Conqueror
{
    struct AnimationComponent;
    struct Model;

    // The runtime that runs an AnimationController (layers, states, transitions, blend trees) and
    // produces AnimationComponent::BoneMatricesGPU.
    class CQ_API AnimationStateMachine
    {
    public:
        // Sync the component parameters with the controller (adds the missing ones, keeps the
        // values)
        static void SyncParameters(AnimationComponent& ac, const AnimationController& controller);
        // Restart the states (when entering Play, when the controller changes)
        static void Reset(AnimationComponent& ac);
        // postPose: the final pose before it is turned into skinning matrices (Animation Rigging
        // constraints)
        static void Update(AnimationComponent& ac, const Model& model, float deltaSeconds, const std::function<void(Pose&)>* postPose = nullptr);

        // For the editor / tools: a state's duration in seconds (weighted by its blend tree)
        static float GetStateDuration(const AnimState& state, const Model& model, const AnimationComponent* ac = nullptr);
        // Blend tree child weights (editor preview)
        static void ComputeBlendWeights(const AnimState& state, const AnimationComponent* ac, std::vector<float>& outWeights);
        static float GetParameterFloat(const AnimationComponent& ac, const std::string& name, float fallback = 0.0f);

        // Montage (Unreal Anim Montage): a playing montage is cut. section empty = the first section. Returns: the playback length
        // (s), 0 = failed
        static float PlayMontage(AnimationComponent& ac, const Model* model, const std::shared_ptr<AnimMontage>& montage,
                                 float rate = 1.0f, const std::string& section = "");
        // blendOut < 0: the montage's own BlendOut time
        static void StopMontage(AnimationComponent& ac, float blendOut = -1.0f);
        static bool JumpToSection(AnimationComponent& ac, const Model* model, const std::string& section);
        // When the from section ends, go to to ("Stop" = end, empty = continue on the timeline)
        static bool SetNextSection(AnimationComponent& ac, const std::string& from, const std::string& to);
    };
}
