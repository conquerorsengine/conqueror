#pragma once

#include <vector>

#include "Core/Base/Base.h"
#include "Core/Animation/Animator.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <string>

// The counterpart of Unity Animation Rigging: bone constraints working on top of the animation pose. The
// constraints are added to entities under the character (the skinned Model) and refer to bones by name; several
// constraints of the same type (two legs, two arms) are set up with separate child entities. The Rig components
// above multiply the weight.
namespace Conqueror
{
    class Scene;
    class Skeleton;

    enum class RigAxis : int { X = 0, NegX, Y, NegY, Z, NegZ };

    struct RigComponent
    {
        float Weight = 1.0f;
    };

    // A root - mid - tip chain (arm / leg) reaches to the target; the hint sets the elbow's / knee's
    // direction
    struct TwoBoneIKConstraintComponent
    {
        float Weight = 1.0f;
        std::string Root, Mid, Tip;
        uint64_t Target = 0;
        uint64_t Hint = 0;
        float TargetPositionWeight = 1.0f;
        float TargetRotationWeight = 0.0f;   // should the tip bone take the target's rotation
    };

    // Turns the bone (head, eyes, weapon) toward the target
    struct MultiAimConstraintComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t Target = 0;
        RigAxis AimAxis = RigAxis::Z;
        RigAxis UpAxis = RigAxis::Y;
        float MaxAngle = 180.0f;             // degrees: the rotation limit
    };

    // A chain of the requested length from the root to the tip (tail, tentacle, spine) reaches to
    // the target with FABRIK
    struct ChainIKConstraintComponent
    {
        float Weight = 1.0f;
        std::string Root, Tip;
        uint64_t Target = 0;
        int MaxIterations = 15;
        float Tolerance = 0.001f;
    };

    // The bone follows its animated pose with a lag (secondary motion: tail, antenna, hair)
    struct DampedTransformComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        float DampPosition = 0.5f;           // 0 stiff .. 1 very loose
        float DampRotation = 0.5f;
        // Runtime
        bool Initialized = false;
        glm::vec3 Position{ 0.0f };
        glm::quat Rotation{ 1, 0, 0, 0 };
    };

    // The bone follows the weighted transform of the source objects like a parent (Unity Multi-Parent Constraint): both hands while a
    // weapon is held, a riding character. Maintain Offset: the relative pose on the first frame is kept
    struct MultiParentConstraintComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t Source1 = 0, Source2 = 0, Source3 = 0;
        float SourceWeight1 = 1.0f, SourceWeight2 = 1.0f, SourceWeight3 = 1.0f;
        bool MaintainOffset = true;
        bool ConstrainPosition = true, ConstrainRotation = true;
        // Runtime
        bool OffsetsCaptured = false;
        glm::mat4 Offsets[3] = { glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f) };
    };

    // The bone's position is the weighted mean of the sources (Unity Multi-Position Constraint),
    // axis by axis
    struct MultiPositionConstraintComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t Source1 = 0, Source2 = 0, Source3 = 0;
        float SourceWeight1 = 1.0f, SourceWeight2 = 1.0f, SourceWeight3 = 1.0f;
        bool MaintainOffset = false;
        glm::vec3 Offset{ 0.0f };
        bool ConstrainX = true, ConstrainY = true, ConstrainZ = true;
        bool OffsetCaptured = false;
        glm::vec3 CapturedOffset{ 0.0f };
    };

    // The bone's rotation is the weighted mean of the sources (Unity Multi-Rotation Constraint)
    struct MultiRotationConstraintComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t Source1 = 0, Source2 = 0, Source3 = 0;
        float SourceWeight1 = 1.0f, SourceWeight2 = 1.0f, SourceWeight3 = 1.0f;
        bool MaintainOffset = false;
        glm::vec3 Offset{ 0.0f };            // degrees
        bool ConstrainX = true, ConstrainY = true, ConstrainZ = true;
        bool OffsetCaptured = false;
        glm::quat CapturedOffset{ 1, 0, 0, 0 };
    };

    enum class RigOverrideSpace : int { World = 0, Local, Pivot };

    // Replaces the bone's transform with a source object or a value entered by hand (Unity Override
    // Transform)
    struct OverrideTransformComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t Source = 0;                 // its transform if set, otherwise Position / Rotation
        RigOverrideSpace Space = RigOverrideSpace::Pivot;
        glm::vec3 Position{ 0.0f };
        glm::vec3 Rotation{ 0.0f };          // degrees
        float PositionWeight = 1.0f, RotationWeight = 1.0f;
    };

    // Spreads the twist of the source bone (the hand: the rotation around its axis) over the intermediate bones (the
    // forearm twist bones) by weight (Unity Twist Correction): the forearm's skin mesh does not collapse when the wrist
    // turns
    struct TwistCorrectionComponent
    {
        float Weight = 1.0f;
        std::string Source;
        RigAxis TwistAxis = RigAxis::Y;
        std::string Twist1, Twist2, Twist3;
        float TwistWeight1 = 0.5f, TwistWeight2 = 0.0f, TwistWeight3 = 0.0f;
    };

    // The bone blends between two sources (Unity Blend Constraint): position and rotation with
    // separate ratios
    struct BlendConstraintComponent
    {
        float Weight = 1.0f;
        std::string Bone;
        uint64_t SourceA = 0, SourceB = 0;
        bool BlendPosition = true, BlendRotation = true;
        float PositionWeight = 0.5f, RotationWeight = 0.5f;   // 0 = A, 1 = B
    };

    // The rotations of a root-to-tip chain are spread smoothly between the root and tip targets (Unity Twist Chain Constraint):
    // spine, tail
    struct TwistChainConstraintComponent
    {
        float Weight = 1.0f;
        std::string Root, Tip;
        uint64_t RootTarget = 0, TipTarget = 0;
    };

    // Godot SpringBoneSimulator3D (VRM spring bone): a bone chain from the root to the tip swings like a spring — hair, tail, ears,
    // skirt, antenna. The tips advance in world space with Verlet (flung when the character runs): inertia (damped with Drag), the
    // return to the rest pose (Stiffness), gravity; the bone lengths are kept. Collider 1..4: they do not go into objects with
    // Sphere / Capsule Colliders (head, shoulder)
    struct SpringBoneComponent
    {
        float Weight = 1.0f;
        std::string Root, Tip;
        float Stiffness = 1.0f;              // the return to the rest pose
        float Drag = 0.4f;                   // 0 undamped .. 1 stops at once
        float GravityPower = 0.0f;           // units / s²
        glm::vec3 GravityDirection{ 0.0f, -1.0f, 0.0f };
        float Radius = 0.02f;                // the joint collision radius
        float TipLength = 0.1f;              // a virtual extension beyond the tip bone (Godot extend end bone): the tip swings too
        uint64_t Collider1 = 0, Collider2 = 0, Collider3 = 0, Collider4 = 0;
        // Runtime (world-space tips)
        bool Initialized = false;
        std::vector<glm::vec3> Current, Prev;
        float Deflection = 0.0f;             // info: the largest deviation of the tips from the rest pose (units)
    };

    namespace RigConstraints
    {
        // At the start of the animation update: group the constraints by their owners (the skinned
        // model)
        CQ_API void BeginFrame(Scene& scene, float dt);
        // Before the pose is turned into skinning matrices: apply this model's constraints
        CQ_API void Apply(Scene& scene, uint32_t modelEntity, const Skeleton& skeleton, Pose& pose);
        CQ_API bool HasConstraints(uint32_t modelEntity);
        // The bone's world transform (the final pose); false if not found
        CQ_API bool GetBoneWorldTransform(Scene& scene, uint32_t modelEntity, const std::string& bone, glm::mat4& out);
        // The bone's transform in the model's own space (the final pose, IK included); independent of the
        // model's world transform
        CQ_API bool GetBoneModelTransform(Scene& scene, uint32_t modelEntity, const std::string& bone, glm::mat4& out);
    }

    void RegisterRigComponents();
}
