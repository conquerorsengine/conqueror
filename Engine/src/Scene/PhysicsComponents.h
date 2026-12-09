#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <vector>

// Unity-style physics components (Character Controller, joints, Constant Force). The fields are
// serialised with ComponentRegistry, drawn in the inspector and exposed to scripts.
namespace Conqueror
{
    struct CharacterControllerComponent
    {
        float SlopeLimit = 45.0f;        // degrees
        float StepOffset = 0.3f;
        float SkinWidth = 0.02f;
        float MinMoveDistance = 0.0f;
        glm::vec3 Center{ 0.0f, 0.0f, 0.0f };
        float Radius = 0.5f;
        float Height = 2.0f;
        float Mass = 70.0f;              // the strength of pushing dynamic bodies
        bool PushRigidbodies = true;

        // Runtime (not serialised)
        bool IsGrounded = false;
        glm::vec3 Velocity{ 0.0f };
        int CollisionFlags = 0;          // 1 sides, 2 above, 4 below
    };

    // Shared joint fields
    struct JointCommon
    {
        uint64_t ConnectedBody = 0;      // the UUID of the connected entity (0 = the world)
        glm::vec3 Anchor{ 0.0f };        // in local space
        float BreakForce = 0.0f;         // 0 = infinite
        float BreakTorque = 0.0f;
        bool EnableCollision = false;
        bool Broken = false;             // runtime
    };

    struct FixedJointComponent : JointCommon
    {
    };

    struct HingeJointComponent : JointCommon
    {
        glm::vec3 Axis{ 1.0f, 0.0f, 0.0f };
        bool UseLimits = false;
        float MinAngle = -90.0f;         // degrees
        float MaxAngle = 90.0f;
        bool UseSpring = false;
        float Spring = 50.0f;
        float Damper = 5.0f;
        float TargetAngle = 0.0f;
        bool UseMotor = false;
        float MotorTargetVelocity = 90.0f; // degrees/second
        float MotorForce = 100.0f;
        float CurrentAngle = 0.0f;       // runtime (degrees)
    };

    struct SliderJointComponent : JointCommon
    {
        glm::vec3 Axis{ 1.0f, 0.0f, 0.0f };
        bool UseLimits = true;
        float MinDistance = -1.0f;
        float MaxDistance = 1.0f;
        bool UseMotor = false;
        float MotorTargetSpeed = 1.0f;
        float MotorForce = 100.0f;
        float CurrentPosition = 0.0f;    // runtime
    };

    struct SpringJointComponent : JointCommon
    {
        glm::vec3 ConnectedAnchor{ 0.0f }; // in the connected body's local space (in world space if it is the world)
        bool AutoConfigureConnectedAnchor = true;
        float Spring = 10.0f;
        float Damper = 0.2f;
        float MinDistance = 0.0f;
        float MaxDistance = 0.0f;        // 0 = the starting distance
    };

    struct CharacterJointComponent : JointCommon
    {
        glm::vec3 Axis{ 1.0f, 0.0f, 0.0f };       // twist axis
        glm::vec3 SwingAxis{ 0.0f, 1.0f, 0.0f };
        float LowTwistLimit = -20.0f;    // degrees
        float HighTwistLimit = 70.0f;
        float Swing1Limit = 40.0f;
        float Swing2Limit = 40.0f;
    };

    struct BallJointComponent : JointCommon
    {
    };

    // Unity ConfigurableJoint: every axis locked / limited / free; the drives (spring + damping) pull toward a target
    // position and rotation. Axis = X, Secondary Axis = Y, Z = X × Y (in the joint's local space).
    enum class JointMotion : int { Locked = 0, Limited, Free };

    struct ConfigurableJointComponent : JointCommon
    {
        glm::vec3 Axis{ 1.0f, 0.0f, 0.0f };
        glm::vec3 SecondaryAxis{ 0.0f, 1.0f, 0.0f };
        JointMotion XMotion = JointMotion::Locked, YMotion = JointMotion::Locked, ZMotion = JointMotion::Locked;
        JointMotion AngularXMotion = JointMotion::Locked, AngularYMotion = JointMotion::Locked, AngularZMotion = JointMotion::Locked;
        float LinearLimit = 1.0f;            // ± m
        float LinearLimitSpring = 0.0f;      // 0 = a hard limit
        float LinearLimitDamper = 0.0f;
        float LowAngularXLimit = -45.0f;     // degrees
        float HighAngularXLimit = 45.0f;
        float AngularYLimit = 45.0f;         // ± degrees
        float AngularZLimit = 45.0f;

        glm::vec3 TargetPosition{ 0.0f };    // in joint space
        glm::vec3 TargetVelocity{ 0.0f };
        float XDriveSpring = 0.0f, XDriveDamper = 0.0f, XDriveMaxForce = 1.0e6f;
        float YDriveSpring = 0.0f, YDriveDamper = 0.0f, YDriveMaxForce = 1.0e6f;
        float ZDriveSpring = 0.0f, ZDriveDamper = 0.0f, ZDriveMaxForce = 1.0e6f;
        glm::vec3 TargetRotation{ 0.0f };    // degrees (Euler)
        glm::vec3 TargetAngularVelocity{ 0.0f }; // degrees/s
        float AngularXDriveSpring = 0.0f, AngularXDriveDamper = 0.0f, AngularXDriveMaxForce = 1.0e6f;
        float AngularYZDriveSpring = 0.0f, AngularYZDriveDamper = 0.0f, AngularYZDriveMaxForce = 1.0e6f;

        // Runtime (not serialised)
        glm::vec3 CurrentPosition{ 0.0f };
        glm::vec3 CurrentRotation{ 0.0f };   // degrees
    };

    // Unity WheelCollider: ray suspension + tyre friction curves. Added to a child of an ancestor with a Rigidbody;
    // it is not a collision shape itself. The motor / brake torque and the steer angle are set from scripts.
    struct WheelFrictionCurve
    {
        float ExtremumSlip = 0.4f;
        float ExtremumValue = 1.0f;
        float AsymptoteSlip = 0.8f;
        float AsymptoteValue = 0.5f;
        float Stiffness = 1.0f;
    };

    // Unity Cloth: a cloth grid simulated with a Jolt soft body (a flag, curtain, cape, tablecloth). The Mesh
    // Renderer's mesh is replaced by the cloth itself; the pinned edge moves with the entity.
    enum class ClothOrientation : int { Vertical = 0, Horizontal };
    enum class ClothPin : int { None = 0, TopEdge, TopCorners, LeftEdge, AllCorners };

    struct ClothComponent
    {
        glm::vec2 Size{ 2.0f, 2.0f };
        int Resolution = 16;                   // cells per edge
        ClothOrientation Orientation = ClothOrientation::Vertical;
        ClothPin Pin = ClothPin::TopEdge;
        float StretchingStiffness = 0.95f;     // 0..1
        float BendingStiffness = 0.2f;         // 0..1
        float Damping = 0.1f;
        float Friction = 0.3f;
        float Thickness = 0.02f;               // collision radius
        float GravityScale = 1.0f;
        int SolverIterations = 6;
        float WindInfluence = 1.0f;            // the Wind Zone effect
        // Runtime
        uint64_t BuiltSignature = 0;
    };

    struct WheelColliderComponent
    {
        float Mass = 20.0f;              // wheel mass (rotational inertia)
        float Radius = 0.4f;
        float WheelDampingRate = 0.25f;  // free rotation damping
        float SuspensionDistance = 0.3f; // suspension travel
        float ForceAppPointDistance = 0.0f; // the point the force is applied at (up from the wheel centre)
        glm::vec3 Center{ 0.0f };        // in local space

        float Spring = 35000.0f;         // N/m
        float Damper = 4500.0f;          // N·s/m
        float TargetPosition = 0.5f;     // 0 fully extended, 1 fully compressed

        float FwdExtremumSlip = 0.4f, FwdExtremumValue = 1.0f, FwdAsymptoteSlip = 0.8f, FwdAsymptoteValue = 0.5f, FwdStiffness = 1.0f;
        float SideExtremumSlip = 0.2f, SideExtremumValue = 1.0f, SideAsymptoteSlip = 0.5f, SideAsymptoteValue = 0.75f, SideStiffness = 1.0f;

        float MotorTorque = 0.0f;        // N·m
        float BrakeTorque = 0.0f;        // N·m
        float SteerAngle = 0.0f;         // degrees (around the local Y axis)
        uint64_t WheelModel = 0;         // the visual wheel (its position and rotation are updated automatically)

        // Runtime (not serialised)
        bool IsGrounded = false;
        float RPM = 0.0f;
        float Compression = 0.0f;        // 0..1
        float ForwardSlip = 0.0f;
        float SidewaysSlip = 0.0f;
        uint64_t HitEntity = 0;
        glm::vec3 HitPoint{ 0.0f };
        glm::vec3 HitNormal{ 0.0f, 1.0f, 0.0f };
        float SuspensionForce = 0.0f;
        float AngularVelocity = 0.0f;    // rad/s (internal)
        float SpinAngle = 0.0f;          // rad (visual)
        float LastCompression = -1.0f;   // m (for damping)
        glm::quat ModelRotOffset{ 1.0f, 0.0f, 0.0f, 0.0f };
        bool ModelOffsetCaptured = false;
    };

    struct ConstantForceComponent
    {
        glm::vec3 Force{ 0.0f };
        glm::vec3 RelativeForce{ 0.0f };
        glm::vec3 Torque{ 0.0f };
        glm::vec3 RelativeTorque{ 0.0f };
    };

    // ════════════════════════════════════════
    //  2D (Box2D)
    // ════════════════════════════════════════
    struct CapsuleCollider2DComponent
    {
        glm::vec2 Offset{ 0.0f };
        glm::vec2 Size{ 0.5f, 1.0f };
        int Direction = 0;               // 0 vertical, 1 horizontal
        float Density = 1.0f;
        float Friction = 0.4f;
        std::string PhysicsMaterial;   // .cqphysmat2d
        float Restitution = 0.0f;
        bool IsTrigger = false;
    };

    struct PolygonCollider2DComponent
    {
        glm::vec2 Offset{ 0.0f };
        std::vector<glm::vec2> Points{ { -0.5f, -0.5f }, { 0.5f, -0.5f }, { 0.5f, 0.5f }, { -0.5f, 0.5f } };
        std::vector<std::vector<glm::vec2>> ExtraPaths;   // the other parts in the sprite's physics shape
        float Density = 1.0f;
        float Friction = 0.4f;
        std::string PhysicsMaterial;   // .cqphysmat2d
        float Restitution = 0.0f;
        bool IsTrigger = false;
    };

    struct EdgeCollider2DComponent
    {
        glm::vec2 Offset{ 0.0f };
        std::vector<glm::vec2> Points{ { -1.0f, 0.0f }, { 1.0f, 0.0f } };
        float EdgeRadius = 0.0f;
        float Friction = 0.4f;
        std::string PhysicsMaterial;   // .cqphysmat2d
        float Restitution = 0.0f;
        bool Loop = false;
    };

    struct Joint2DCommon
    {
        uint64_t ConnectedBody = 0;      // UUID (0 = the world)
        glm::vec2 Anchor{ 0.0f };        // local
        glm::vec2 ConnectedAnchor{ 0.0f };
        bool AutoConfigureConnectedAnchor = true;
        bool EnableCollision = false;
        float BreakForce = 0.0f;         // 0 = infinite
        float BreakTorque = 0.0f;
        bool Broken = false;             // runtime
    };

    struct DistanceJoint2DComponent : Joint2DCommon
    {
        bool AutoConfigureDistance = true;
        float Distance = 1.0f;
        bool MaxDistanceOnly = false;    // rope: only the maximum distance
    };

    struct SpringJoint2DComponent : Joint2DCommon
    {
        bool AutoConfigureDistance = true;
        float Distance = 1.0f;
        float Frequency = 1.0f;          // Hz
        float DampingRatio = 0.0f;
    };

    struct HingeJoint2DComponent : Joint2DCommon
    {
        bool UseMotor = false;
        float MotorSpeed = 0.0f;         // degrees/s
        float MaxMotorTorque = 10000.0f;
        bool UseLimits = false;
        float LowerAngle = 0.0f;         // degrees
        float UpperAngle = 359.0f;
        float CurrentAngle = 0.0f;       // runtime
    };

    struct SliderJoint2DComponent : Joint2DCommon
    {
        float Angle = 0.0f;              // slide direction (degrees, local)
        bool UseMotor = false;
        float MotorSpeed = 0.0f;
        float MaxMotorForce = 10000.0f;
        bool UseLimits = false;
        float LowerTranslation = 0.0f;
        float UpperTranslation = 1.0f;
        float CurrentTranslation = 0.0f; // runtime
    };

    struct WheelJoint2DComponent : Joint2DCommon
    {
        float Angle = 90.0f;             // suspension axis (degrees)
        float SuspensionFrequency = 2.0f;
        float SuspensionDamping = 0.7f;
        bool UseMotor = false;
        float MotorSpeed = 0.0f;         // degrees/s
        float MaxMotorTorque = 10000.0f;
    };

    struct FixedJoint2DComponent : Joint2DCommon
    {
        float Frequency = 0.0f;          // 0 = rigid
        float DampingRatio = 0.0f;
    };

    // Unity FrictionJoint2D: slows the relative motion between two bodies (or a body and the world) with a force / torque
    // limit (floor friction in top-down games)
    struct FrictionJoint2DComponent : Joint2DCommon
    {
        float MaxForce = 1.0f;           // N
        float MaxTorque = 1.0f;          // N·m
    };

    // Unity RelativeJoint2D: keeps two bodies at a given relative position and angle (springy, force / torque
    // limited)
    struct RelativeJoint2DComponent : Joint2DCommon
    {
        float MaxForce = 10000.0f;
        float MaxTorque = 10000.0f;
        float CorrectionScale = 0.3f;    // 0..1: the error correction speed
        bool AutoConfigureOffset = true; // keep the initial relative position
        glm::vec2 LinearOffset{ 0.0f };  // in the connected body's local space
        float AngularOffset = 0.0f;      // degrees
    };

    // Unity TargetJoint2D: pulls a point of the body to a target in the world with a spring (mouse drag,
    // a hook)
    struct TargetJoint2DComponent
    {
        glm::vec2 Anchor{ 0.0f };        // local
        glm::vec2 Target{ 0.0f };        // world (may be changed while running)
        bool AutoConfigureTarget = true; // at the start target = the anchor's world position
        float MaxForce = 10000.0f;
        float DampingRatio = 1.0f;
        float Frequency = 5.0f;          // Hz
        float BreakForce = 0.0f;         // 0 = infinite
        bool Broken = false;             // runtime
    };

    // Unity CompositeCollider2D: merges the Box / Circle / Capsule / Polygon / Tilemap colliders on itself and its
    // children (down to the next Rigidbody 2D) into a single shape. Outlines: one-way chains (no catching on tile
    // edges), Polygons: boxes covering the union (for triggers / bodies with mass).
    enum class CompositeGeometryType : int { Outlines = 0, Polygons };

    struct CompositeCollider2DComponent
    {
        CompositeGeometryType GeometryType = CompositeGeometryType::Outlines;
        float VertexDistance = 0.05f;    // the sampling spacing for non-rectangular shapes (metres)
        float Density = 1.0f;
        float Friction = 0.4f;
        std::string PhysicsMaterial;   // .cqphysmat2d
        float Restitution = 0.0f;
        bool IsTrigger = false;
        // Runtime (info): the contour / box count in the last merge
        int OutlineCount = 0;
        int ShapeCount = 0;
    };

    // Unity ConstantForce2D: a constant force and torque on every physics step
    struct ConstantForce2DComponent
    {
        glm::vec2 Force{ 0.0f };         // in world space
        glm::vec2 RelativeForce{ 0.0f }; // in the body's local space
        float Torque = 0.0f;
    };

    struct PlatformEffector2DComponent
    {
        bool UseOneWay = true;           // a platform passable from below
        float SurfaceArc = 180.0f;       // the solid surface arc (degrees)
        float RotationalOffset = 0.0f;
    };

    struct AreaEffector2DComponent
    {
        float ForceAngle = 0.0f;         // degrees
        bool UseGlobalAngle = false;
        float ForceMagnitude = 0.0f;
        float Drag = 0.0f;
        float AngularDrag = 0.0f;
    };

    struct PointEffector2DComponent
    {
        float ForceMagnitude = 0.0f;     // negative = attraction
        float DistanceScale = 1.0f;
        int ForceMode = 1;               // 0 constant, 1 inverse linear, 2 inverse square
        float Drag = 0.0f;
        float AngularDrag = 0.0f;
    };

    struct SurfaceEffector2DComponent
    {
        float Speed = 1.0f;              // conveyor belt speed
    };

    struct BuoyancyEffector2DComponent
    {
        float SurfaceLevel = 0.0f;       // local Y
        float Density = 2.0f;
        float LinearDrag = 1.0f;
        float AngularDrag = 1.0f;
        float FlowAngle = 0.0f;
        float FlowMagnitude = 0.0f;
    };
}
