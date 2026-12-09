#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Unity / Unreal style gameplay components: line and trail renderers, LOD group, constraints, wind
// zone, camera follow, rotator, projectile movement, sorting group.
namespace Conqueror
{
    enum class RibbonAlignment : int { View = 0, TransformZ };
    enum class RibbonTextureMode : int { Stretch = 0, Tile };
    enum class RibbonBlend : int { Alpha = 0, Additive };

    struct LineRendererComponent
    {
        std::vector<glm::vec3> Positions{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
        bool UseWorldSpace = false;
        bool Loop = false;
        float StartWidth = 0.1f;
        float EndWidth = 0.1f;
        glm::vec4 StartColor{ 1.0f };
        glm::vec4 EndColor{ 1.0f };
        RibbonAlignment Alignment = RibbonAlignment::View;
        RibbonTextureMode TextureMode = RibbonTextureMode::Stretch;
        RibbonBlend Blend = RibbonBlend::Alpha;
        std::string Texture;
        float Emissive = 1.0f;
    };

    struct TrailRendererComponent
    {
        float Time = 1.0f;               // lifetime of the points (s)
        float MinVertexDistance = 0.1f;
        float StartWidth = 0.3f;
        float EndWidth = 0.0f;
        glm::vec4 StartColor{ 1.0f };
        glm::vec4 EndColor{ 1.0f, 1.0f, 1.0f, 0.0f };
        bool Emitting = true;
        RibbonTextureMode TextureMode = RibbonTextureMode::Stretch;
        RibbonBlend Blend = RibbonBlend::Alpha;
        std::string Texture;
        float Emissive = 1.0f;
    };

    struct LODGroupComponent
    {
        // A child entity (UUID) and a screen height threshold (%) per level: level i is chosen if the ratio
        // >= the threshold
        uint64_t LOD0 = 0, LOD1 = 0, LOD2 = 0, LOD3 = 0;
        float Threshold0 = 60.0f, Threshold1 = 30.0f, Threshold2 = 10.0f, Threshold3 = 1.0f;
        float Size = 2.0f;               // object size (world units)
        bool CullBelowLast = true;
        int CurrentLOD = 0;              // runtime (-1 = hidden)
    };

    struct ConstraintCommon
    {
        bool IsActive = true;
        float Weight = 1.0f;
        uint64_t Source = 0;             // target entity UUID
    };

    struct LookAtConstraintComponent : ConstraintCommon
    {
        float Roll = 0.0f;               // degrees
        glm::vec3 RotationOffset{ 0.0f };
        bool UseWorldUp = true;
    };

    struct AimConstraintComponent : ConstraintCommon
    {
        glm::vec3 AimVector{ 0.0f, 0.0f, 1.0f };
        glm::vec3 UpVector{ 0.0f, 1.0f, 0.0f };
        glm::vec3 WorldUpVector{ 0.0f, 1.0f, 0.0f };
        glm::vec3 RotationOffset{ 0.0f };
    };

    struct PositionConstraintComponent : ConstraintCommon
    {
        glm::vec3 Offset{ 0.0f };
        bool FreezeX = false, FreezeY = false, FreezeZ = false;
    };

    struct RotationConstraintComponent : ConstraintCommon
    {
        glm::vec3 Offset{ 0.0f };        // degrees
        bool FreezeX = false, FreezeY = false, FreezeZ = false;
    };

    struct ScaleConstraintComponent : ConstraintCommon
    {
        glm::vec3 Offset{ 1.0f };
    };

    struct ParentConstraintComponent : ConstraintCommon
    {
        glm::vec3 PositionOffset{ 0.0f }; // in the target's local space
        glm::vec3 RotationOffset{ 0.0f }; // degrees
        bool CaptureOffsetOnStart = true;
        bool OffsetCaptured = false;      // runtime
    };

    enum class WindZoneMode : int { Directional = 0, Spherical };

    struct WindZoneComponent
    {
        WindZoneMode Mode = WindZoneMode::Directional;
        float Radius = 20.0f;
        float Main = 1.0f;
        float Turbulence = 1.0f;
        float PulseMagnitude = 0.5f;
        float PulseFrequency = 0.01f;
        bool AffectRigidbodies = false;
        float RigidbodyForceScale = 1.0f;
    };

    // Unity ParticleSystemForceField: a directional force on the particles inside the shape, pull toward the
    // centre, vortex and drag
    enum class ForceFieldShape : int { Sphere = 0, Hemisphere, Cylinder, Box };

    struct ParticleForceFieldComponent
    {
        ForceFieldShape Shape = ForceFieldShape::Sphere;
        float StartRange = 0.0f;         // inner radius (no effect inside it)
        float EndRange = 5.0f;           // outer radius / box half size
        float Length = 5.0f;             // the cylinder length (local Y)
        glm::vec3 Directional{ 0.0f };   // a constant acceleration on the local axes (m/s²)
        float Gravity = 0.0f;            // acceleration toward the centre (+) / outward (-)
        float GravityFocus = 0.0f;       // 0: pulls toward the centre, 1: toward the surface
        float RotationSpeed = 0.0f;      // vortex around the local Y axis (rad/s)
        float RotationAttraction = 0.5f; // 0..1: how much the velocity is pulled into the vortex
        float Drag = 0.0f;               // 1/s
        bool MultiplyDragByVelocity = false;
    };

    enum class CameraFollowMode : int { Follow = 0, Orbit, SideScroller, TopDown };

    struct CameraFollowComponent
    {
        uint64_t Target = 0;
        CameraFollowMode Mode = CameraFollowMode::Follow;
        glm::vec3 Offset{ 0.0f, 3.0f, -6.0f };
        float PositionDamping = 0.15f;   // seconds (0 = immediate)
        float RotationDamping = 0.1f;
        bool LookAtTarget = true;
        glm::vec3 LookOffset{ 0.0f, 1.0f, 0.0f };
        float OrbitDistance = 6.0f;
        float OrbitYaw = 0.0f;           // degrees
        float OrbitPitch = 20.0f;
        bool MouseOrbit = true;          // Orbit: rotate with the right mouse button
        float OrbitSensitivity = 0.2f;
        glm::vec2 DeadZone{ 0.0f };      // SideScroller: dead zone
    };

    struct RotatorComponent
    {
        glm::vec3 RotationRate{ 0.0f, 90.0f, 0.0f }; // degrees/s
        bool LocalSpace = true;
        bool RunInEditor = false;
    };

    struct ProjectileMovementComponent
    {
        float InitialSpeed = 20.0f;
        float MaxSpeed = 0.0f;           // 0 = unlimited
        float GravityScale = 0.0f;
        bool RotationFollowsVelocity = true;
        bool ShouldBounce = false;
        float Bounciness = 0.6f;
        float Lifetime = 0.0f;           // 0 = infinite; the entity is deleted when it is full
        glm::vec3 Velocity{ 0.0f };      // runtime
        float Age = 0.0f;                // runtime
        bool Initialized = false;        // runtime
    };

    struct SortingGroupComponent
    {
        int SortingLayer = 0;
        int OrderInLayer = 0;
    };

    // The root of a prefab instance: the source .cqprefab (Apply / Revert / Select Asset)
    struct PrefabInstanceComponent
    {
        std::string Prefab;
    };
}
