#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

// Articulation Body (Unity): a chain of bodies connected by joints, like a robot arm, a crane or a vehicle suspension. Each link is
// an object; it connects to the Articulation Body above it in the hierarchy with a joint type (Fixed / Prismatic / Revolute /
// Spherical). If the root is Immovable it stays fixed in place. Drives pull the joint toward a target position / velocity with a PD
// force. When the game starts each link is set up as a body with a six-degrees-of-freedom joint to its parent link.
namespace Conqueror
{
    class Scene;

    enum class ArticulationJointType : int { Fixed = 0, Prismatic, Revolute, Spherical };
    enum class ArticulationMotion : int { Locked = 0, Limited, Free };
    enum class ArticulationAxis : int { X = 0, Y, Z };

    struct ArticulationDrive
    {
        float LowerLimit = -90.0f;            // degrees (prismatic: m)
        float UpperLimit = 90.0f;
        float Stiffness = 0.0f;
        float Damping = 0.0f;
        float ForceLimit = 1.0e6f;
        float Target = 0.0f;                  // degrees (prismatic: m)
        float TargetVelocity = 0.0f;          // degrees/s (prismatic: m/s)
    };

    struct ArticulationBodyComponent
    {
        float Mass = 1.0f;
        bool Immovable = false;               // root only: fixed in place
        bool UseGravity = true;
        float LinearDamping = 0.05f;
        float AngularDamping = 0.05f;
        ArticulationJointType JointType = ArticulationJointType::Revolute;
        glm::vec3 AnchorPosition{ 0.0f };     // the joint point in this object's local space
        glm::vec3 AnchorRotation{ 0.0f };     // degrees: the joint frame (X = the rotation / slide axis)
        ArticulationAxis PrismaticAxis = ArticulationAxis::X;
        ArticulationMotion LinearMotion = ArticulationMotion::Limited;   // prismatic
        ArticulationMotion TwistMotion = ArticulationMotion::Limited;    // revolute / spherical X
        ArticulationMotion SwingYMotion = ArticulationMotion::Limited;   // spherical
        ArticulationMotion SwingZMotion = ArticulationMotion::Limited;
        ArticulationDrive XDrive;             // revolute / prismatic / spherical twist
        ArticulationDrive YDrive;             // spherical swing Y
        ArticulationDrive ZDrive;             // spherical swing Z

        // Runtime (info)
        float JointPosition = 0.0f;           // the main degree of freedom: degrees (prismatic: m)
        bool IsRoot = false;
    };

    namespace Articulations
    {
        // When the game starts (before the physics is set up): the bodies and joints for the links
        CQ_API void PrepareRuntime(Scene& scene);
        // Before every physics step: the drive targets; after it: the joint positions
        CQ_API void PreStep(Scene& scene);
        CQ_API void PostStep(Scene& scene);
    }

    void RegisterArticulationComponents();
}
