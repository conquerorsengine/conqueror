#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Ragdoll (Unreal Physics Asset, automatic): long enough bones are chosen from the skeleton, and for each a
// capsule physics body and a character joint to the parent body (swing / twist limits) are set up. While
// active, the pose comes from the bodies instead of the animation; unchosen bones (head, fingers ...) stay
// attached to the parent bone.
namespace Conqueror
{
    class Scene;
    struct RagdollRuntime;

    struct RagdollComponent
    {
        bool StartActive = false;         // ragdoll as soon as the game starts
        std::string PhysicsAsset;         // .cqphysicsasset: the bodies from the file (automatic from the skeleton if empty)
        float TotalMass = 60.0f;
        float RadiusScale = 0.22f;        // capsule radius = bone length x scale
        float MinBoneLength = 0.06f;      // relative to the skeleton's height (shorter bones get no body)
        int MaxBodies = 20;
        float SwingLimit = 40.0f;         // degrees
        float TwistLimit = 25.0f;
        float LinearDamping = 0.1f;

        // Runtime
        bool Simulating = false;
        int BodyCount = 0;
        std::shared_ptr<RagdollRuntime> Runtime;

        RagdollComponent() = default;
        RagdollComponent(const RagdollComponent& o)
            : StartActive(o.StartActive), PhysicsAsset(o.PhysicsAsset), TotalMass(o.TotalMass), RadiusScale(o.RadiusScale), MinBoneLength(o.MinBoneLength),
              MaxBodies(o.MaxBodies), SwingLimit(o.SwingLimit), TwistLimit(o.TwistLimit), LinearDamping(o.LinearDamping) {}
        RagdollComponent& operator=(const RagdollComponent& o)
        {
            StartActive = o.StartActive; PhysicsAsset = o.PhysicsAsset; TotalMass = o.TotalMass; RadiusScale = o.RadiusScale; MinBoneLength = o.MinBoneLength;
            MaxBodies = o.MaxBodies; SwingLimit = o.SwingLimit; TwistLimit = o.TwistLimit; LinearDamping = o.LinearDamping;
            Simulating = false; BodyCount = 0; Runtime.reset();
            return *this;
        }
    };

    namespace Ragdoll
    {
        // Build the bodies from the animated pose and hand them to the physics; the impulse (world, N·s) is applied to the
        // body nearest to point. impulse: to the body nearest to point if given; with wholeBody, to all bodies in
        // proportion to the mass (all get the same velocity: flung as a whole like a pushed / falling character, no single
        // limb speeds up enough to fly off)
        CQ_API bool Activate(Scene& scene, uint32_t entity, const glm::vec3& impulse = glm::vec3(0.0f), const glm::vec3& point = glm::vec3(0.0f),
                             bool wholeBody = false);
        // Remove the bodies, back to the animation
        CQ_API void Deactivate(Scene& scene, uint32_t entity);
        // Skinning matrices from the active ragdoll's pose (instead of the animation update); false = no
        // ragdoll
        CQ_API bool ApplyPose(Scene& scene, uint32_t entity, std::vector<glm::mat4>& outSkinning);
        // Start the StartActive ones (game start)
        CQ_API void Update(Scene& scene);
    }

    // Physics Asset generation: the names of the model's bones that can get a body
    CQ_API std::vector<std::string> RagdollBoneNames(const std::string& modelPath);
    void RegisterRagdollComponents();
}
