#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <deque>

// The counterparts of Unity's XR Interaction Toolkit: XR Origin (the player's root, camera = head), XR Controller (hand), XR
// Ray Interactor (a ray / teleport arc from the hand), XR Grab Interactable (an object grabbed and thrown), Teleportation Area
// / Anchor, the Snap Turn and Continuous Move providers. While no headset is connected the XR Device Simulator runs (as in
// Unity): the mouse is the head, right click right-hand grab, left click trigger, F / G left-hand grab / trigger, Space held
// the teleport arc, Q / E snap turn, WASD walking.
namespace Conqueror
{
    class Scene;

    struct XROriginComponent
    {
        float CameraYOffset = 1.36f;          // eye height without a headset (m)
        float LookSensitivity = 0.12f;        // simulator: mouse -> degrees
        // Runtime
        float HeadYaw = 0.0f, HeadPitch = 0.0f;
        bool CursorLocked = false;
    };

    enum class XRHand : int { Left = 0, Right };

    struct XRControllerComponent
    {
        XRHand Hand = XRHand::Right;
        // Runtime
        bool Grip = false, Trigger = false, Teleport = false;
        glm::vec3 Velocity{ 0.0f };           // for throwing (the peak speed of the last short period)
        std::deque<std::pair<float, glm::vec3>> History;
    };

    enum class XRLineType : int { Straight = 0, Projectile };

    struct XRRayInteractorComponent
    {
        XRLineType LineType = XRLineType::Straight;   // Projectile: the teleport arc
        float MaxDistance = 30.0f;
        float Velocity = 8.5f;                // arc launch speed (m/s)
        float LineWidth = 0.01f;
        glm::vec4 ValidColor{ 1.0f, 1.0f, 1.0f, 1.0f };
        glm::vec4 InvalidColor{ 1.0f, 0.3f, 0.3f, 1.0f };
        // Runtime
        uint64_t Hovered = 0;
        uint64_t Selected = 0;
        glm::mat4 AttachOffset{ 1.0f };       // the held object, relative to the hand
        bool HasTarget = false;
        glm::vec3 TargetPoint{ 0.0f };
        uint64_t TargetAnchor = 0;
        bool PrevGrip = false, PrevTrigger = false, PrevTeleport = false;   // edge detection
    };

    enum class XRMovementType : int { VelocityTracking = 0, Kinematic, Instantaneous };

    struct XRGrabInteractableComponent
    {
        XRMovementType MovementType = XRMovementType::VelocityTracking;
        bool TrackRotation = true;
        bool ThrowOnDetach = true;
        float ThrowVelocityScale = 1.5f;
        // Runtime
        bool IsSelected = false;
        bool IsHovered = false;
    };

    struct TeleportationAreaComponent
    {
        bool MatchOrientation = false;
    };

    struct TeleportationAnchorComponent
    {
        bool MatchOrientation = true;         // after teleporting, turn to the direction this object faces
    };

    struct SnapTurnProviderComponent
    {
        float TurnAmount = 45.0f;
    };

    struct ContinuousMoveProviderComponent
    {
        float MoveSpeed = 2.0f;
        bool EnableStrafe = true;
    };

    namespace XRInteraction
    {
        // Every frame in the game (before the scripts): simulator input, head / hand poses, rays, grabbing,
        // teleporting
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void Stop(Scene& scene);
        // Automation / tests: force the simulator buttons (-1 free)
        CQ_API void SetSimulatedButtons(int hand, int grip, int trigger, int teleport);
    }

    void RegisterXRComponents();
}
