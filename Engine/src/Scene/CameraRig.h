#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>

// A Cinemachine-like virtual camera system:
//  - Virtual Camera: the active virtual camera with the highest priority is "live"; body (follow / over the shoulder / orbital)
//    and aim (look-at) behaviours, damping, noise (handheld camera shake), FOV and dutch.
//  - Camera Brain: on the real camera; follows the live virtual camera and blends smoothly when it changes.
//  - Impulse Source / Listener: camera shake on events like explosions and impacts.
namespace Conqueror
{
    class Scene;

    enum class VCamBody : int { DoNothing = 0, Follow, ThirdPerson, Orbital };
    enum class VCamAim : int { DoNothing = 0, Composer, HardLookAt, SameAsFollowTarget };
    enum class VCamBinding : int { World = 0, LockToTargetWithWorldUp, LockToTarget };
    enum class CameraBlendCurve : int { EaseInOut = 0, Linear, Cut };

    struct VirtualCameraComponent
    {
        int Priority = 10;
        uint64_t Follow = 0;              // the followed entity
        uint64_t LookAt = 0;              // the entity looked at (Follow if empty)

        VCamBody Body = VCamBody::Follow;
        VCamBinding Binding = VCamBinding::LockToTargetWithWorldUp;
        glm::vec3 FollowOffset{ 0.0f, 2.5f, 6.0f };   // behind the target (+Z = back)
        glm::vec3 PositionDamping{ 0.4f, 0.4f, 0.4f };  // s (0 = sert)

        // Over the shoulder (Third Person)
        glm::vec3 ShoulderOffset{ 0.6f, 1.6f, 0.0f };
        float CameraDistance = 3.5f;
        bool AvoidObstacles = true;
        float CameraRadius = 0.2f;

        // Orbital: turns with the mouse
        float OrbitRadius = 6.0f;
        float OrbitHeight = 2.0f;
        bool OrbitInput = true;           // turn with the mouse
        float OrbitSpeed = 0.25f;         // degrees / pixel
        float OrbitYaw = 0.0f;            // degrees (changes while running)
        float OrbitPitch = 15.0f;

        VCamAim Aim = VCamAim::Composer;
        float AimDamping = 0.3f;          // s
        glm::vec3 LookAtOffset{ 0.0f, 1.0f, 0.0f };

        float FieldOfView = 60.0f;        // degrees (vertical)
        float Dutch = 0.0f;               // degrees (dutch)

        // Noise (a Perlin-like handheld camera)
        float NoiseAmplitude = 0.0f;      // degrees
        float NoiseFrequency = 1.0f;

        float ImpulseGain = 1.0f;         // Impulse Listener gain (0 = does not shake)

        // Runtime
        bool Live = false;
        bool Initialized = false;
        glm::vec3 StatePosition{ 0.0f };
        glm::quat StateRotation{ 1, 0, 0, 0 };
        float NoiseTime = 0.0f;
        float EffectiveFov = -1.0f;       // this frame's FOV from extensions like Follow Zoom (< 0: FieldOfView)
        // The final pose after the extensions (Confiner, Deoccluder, Group Framing): the body's damped state
        // (State*) is not disturbed
        glm::vec3 FinalPosition{ 0.0f };
        glm::quat FinalRotation{ 1, 0, 0, 0 };
    };

    // ── Cinemachine extensions (added to the virtual camera's entity) ──

    // Confiner 3D: the virtual camera stays inside a volume (the box of the Bounding Volume entity: its Box Collider's box if it has one,
    // otherwise position + scale)
    struct CinemachineConfiner3DComponent
    {
        uint64_t BoundingVolume = 0;
        float SlowingDistance = 0.0f;     // slows down from this distance to the edge (0 = a hard limit)
    };

    // Confiner 2D: the virtual camera stays inside a 2D shape (Box Collider 2D / Polygon Collider 2D; otherwise a position +
    // scale box)
    struct CinemachineConfiner2DComponent
    {
        uint64_t BoundingShape = 0;
    };

    // Deoccluder: if there is a collider between the target and the camera, the camera is pulled forward
    // toward the target (the view opens)
    struct CinemachineDeoccluderComponent
    {
        uint32_t CollideAgainst = 0xFFFFFFFFu;   // layers
        float CameraRadius = 0.2f;
        float MinimumDistanceFromTarget = 0.3f;
        float Damping = 0.2f;                     // s: pulling back when the obstacle leaves
        // Runtime
        float Pull = 0.0f;                        // the distance pulled toward the target
    };

    // Group Framing: if the Follow / LookAt target is a Target Group, the camera comes to a distance where the
    // group fits on screen (Dolly)
    struct CinemachineGroupFramingComponent
    {
        float FramingSize = 0.8f;         // how much of the screen the group covers (0..1)
        float Damping = 1.0f;             // s
        float MinDistance = 1.0f, MaxDistance = 100.0f;
        // Runtime
        float Distance = -1.0f;
    };

    // Follow Zoom: the FOV is adjusted so the Width-metre area around the target keeps a constant size on
    // screen
    struct CinemachineFollowZoomComponent
    {
        float Width = 2.0f;               // m
        float MinFov = 3.0f, MaxFov = 60.0f;
        float Damping = 1.0f;             // s
        // Runtime
        float Fov = -1.0f;
    };

    // Target Group: a group the cameras can follow; this entity is put at the weighted centre of the targets
    // every frame
    struct CinemachineTargetGroupComponent
    {
        uint64_t Target1 = 0, Target2 = 0, Target3 = 0, Target4 = 0;
        float Weight1 = 1.0f, Weight2 = 1.0f, Weight3 = 1.0f, Weight4 = 1.0f;
        float Radius1 = 1.0f, Radius2 = 1.0f, Radius3 = 1.0f, Radius4 = 1.0f;
        // Runtime: the sphere containing the group
        float BoundingRadius = 0.0f;
    };

    // Impulse Listener (Unity Cinemachine): this virtual camera's reaction to Impulse Source shakes. If present it replaces the Virtual
    // Camera's Impulse Gain field
    struct CinemachineImpulseListenerComponent
    {
        float Gain = 1.0f;                // 0 = does not shake
        bool Use2DDistance = false;       // the distance to the source ignoring Z (2D games)
        bool UseCameraSpace = true;       // the shake in the camera's own axes (right / up / forward)
        float FrequencyGain = 1.0f;       // the vibration speed multiplier
    };

    struct CameraBrainComponent
    {
        float DefaultBlend = 1.5f;        // s
        CameraBlendCurve BlendCurve = CameraBlendCurve::EaseInOut;
        bool ApplyFieldOfView = true;
        // Runtime
        uint64_t ActiveCamera = 0;        // the live virtual camera (UUID)
        float BlendProgress = 1.0f;       // 0..1
        glm::vec3 BlendFromPosition{ 0.0f };
        glm::quat BlendFromRotation{ 1, 0, 0, 0 };
        float BlendFromFov = 60.0f;
        bool HasPose = false;
    };

    struct ImpulseSourceComponent
    {
        float Amplitude = 1.0f;           // metres (position shake) — the angular shake is derived from it too
        float Frequency = 12.0f;          // Hz
        float Duration = 0.4f;            // s
        float Radius = 30.0f;             // no effect beyond this distance
        bool GenerateOnStart = false;
        bool GenerateOnCollision = false; // on collision (needs a Rigidbody)
    };

    namespace CameraRig
    {
        // From scripts: ImpulseGenerate(source, strength)
        CQ_API void GenerateImpulse(Scene& scene, uint32_t sourceEntity, float strength = 1.0f);
        CQ_API void GenerateImpulseAt(Scene& scene, const glm::vec3& position, float amplitude, float frequency, float duration, float radius);
        CQ_API void LateUpdate(Scene& scene, float dt);
        CQ_API void OnCollision(Scene& scene, uint32_t entity, float impulse);
        CQ_API void Reset(Scene* scene);
    }

    void RegisterCameraRigComponents();
}
