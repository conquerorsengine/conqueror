#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

// Parts of Unreal's game framework:
//  - Player Start: the point where the player spawns (chosen by an optional tag)
//  - Game Mode: when the game starts it creates the default player prefab (Default Pawn) at a Player Start,
//    makes its camera the primary one, and provides respawning from scripts (RestartPlayer)
//  - Spring Arm: a camera boom — keeps its children (the camera) behind the target, shortens if an obstacle gets in between,
//    smooth following with position / rotation lag
namespace Conqueror
{
    class Scene;

    struct PlayerStartComponent
    {
        std::string StartTag;            // if not empty, the Game Mode uses it only for spawns asking for this tag
        bool Enabled = true;
    };

    enum class PlayerStartChoice : int { First = 0, Random, RoundRobin };

    struct GameModeComponent
    {
        std::string DefaultPawn;         // .cqprefab
        std::string PlayerStartTag;      // empty = any Player Start
        PlayerStartChoice ChooseStart = PlayerStartChoice::First;
        bool SpawnOnStart = true;
        bool PossessCamera = true;       // make the pawn's (or its children's) camera the primary one
        float RespawnDelay = 2.0f;

        // Runtime
        uint32_t Pawn = 0xFFFFFFFFu;
        int Spawns = 0;
        float RespawnTimer = -1.0f;
        int NextStart = 0;
        bool PendingSpawnEvents = false;   // the OnPlayerSpawned / OnPossessed events of the spawn at game start
    };

    struct SpringArmComponent
    {
        float TargetArmLength = 4.0f;
        glm::vec3 SocketOffset{ 0.0f, 0.0f, 0.0f };   // in arm space (an offset from the arm's tip)
        glm::vec3 TargetOffset{ 0.0f, 0.0f, 0.0f };   // in world space (an offset of the arm's start point)
        bool DoCollisionTest = true;
        float ProbeSize = 0.15f;
        bool EnableCameraLag = false;
        float CameraLagSpeed = 10.0f;
        bool UseControlRotation = false;               // true: ControlYaw / ControlPitch (driven by a script), false: the arm's own rotation
        float ControlYaw = 0.0f;
        float ControlPitch = -15.0f;

        // Runtime (info)
        float CurrentLength = 0.0f;
        bool Colliding = false;
        glm::vec3 LaggedSocket{ 0.0f };
        bool HasLagged = false;
    };

    // Bone Attachment (Unreal socket): attaches the entity to a bone of the skinned model among its ancestors (a
    // weapon, a hat, a lantern). Every frame after the animation, the entity's world transform = bone * offset (its
    // scale is kept).
    struct BoneAttachmentComponent
    {
        std::string Bone = "hand_r";
        glm::vec3 PositionOffset{ 0.0f };     // in bone space (metres)
        glm::vec3 RotationOffset{ 0.0f };     // in bone space (degrees)
    };

    namespace GameFramework
    {
        // After the animations are evaluated (at the end of Scene::UpdateAnimators)
        CQ_API void UpdateBoneAttachments(Scene& scene);
        CQ_API void BeginPlay(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void LateUpdate(Scene& scene, float dt);
        // Recreate the default pawn (the old one is deleted if any); the created entity or NullEntity
        CQ_API uint32_t RestartPlayer(Scene& scene, const std::string& startTag = "");
        CQ_API uint32_t FindPlayerStart(Scene& scene, const std::string& startTag = "");
        CQ_API uint32_t GetPawn(Scene& scene);
        CQ_API void ScheduleRespawn(Scene& scene, float delay = -1.0f);
    }

    void RegisterGameFrameworkComponents();
}
