#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>

namespace Conqueror
{
    // Components like Unity Netcode. NetworkSession (Networking/Multiplayer) processes them at run time.

    // The session settings in the scene (Unity: NetworkManager)
    struct NetworkManagerComponent
    {
        int Transport = 0;                 // 0 UDP (ENet), 1 Steam (P2P)
        std::string Address = "127.0.0.1";
        int Port = 7777;
        int MaxClients = 16;
        float TickRate = 30.0f;            // state send rate (Hz)
        float InterpolationDelay = 0.1f;   // client interpolation delay (s)
        std::string PlayerPrefab;          // created for every connecting client (owned by the client)
        glm::vec3 SpawnPoint{ 0.0f };
        float SpawnSpacing = 2.0f;         // the players spaced out on the X axis
        int AutoStart = 0;                 // 0 none, 1 Host, 2 Server, 3 Client (in Play / in a built game)
    };

    // An entity replicated over the network (Unity: NetworkObject)
    struct NetworkObjectComponent
    {
        std::string Prefab;                // the prefab for dynamic spawning (empty for scene objects)
        bool DestroyWithOwner = true;

        // Runtime (not serialised)
        uint64_t NetworkId = 0;
        uint32_t OwnerClientId = 0;        // 0 = server / host
        bool Spawned = false;
    };

    struct NetworkSnapshot
    {
        double Time = 0.0;
        glm::vec3 Position{ 0.0f };
        glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 Scale{ 1.0f };
    };

    // Unity NetworkRigidbody: the body is made kinematic on copies without authority (its motion comes
    // from the network)
    struct NetworkRigidbodyComponent
    {
        bool AutoUpdateKinematicState = true;   // if off, a remote copy simulates its own physics
    };

    // Unity NetworkAnimator: replicates the Animation (state machine) parameters from the authority
    // to the others
    struct NetworkAnimatorComponent
    {
        bool SyncFloats = true;
        bool SyncInts = true;
        bool SyncBools = true;
        bool SyncTriggers = true;
        float FloatThreshold = 0.01f;
        // Runtime: the last values sent
        std::unordered_map<std::string, float> Sent;
    };

    // Transform replication (Unity: NetworkTransform)
    struct NetworkTransformComponent
    {
        bool SyncPosition = true;
        bool SyncRotation = true;
        bool SyncScale = false;
        int Authority = 0;                 // 0 Server, 1 Owner (the client drives its own object)
        bool Interpolate = true;
        float PositionThreshold = 0.001f;  // not sent unless it changed by this much
        float RotationThreshold = 0.1f;    // degrees

        // Runtime
        glm::vec3 LastSentPosition{ 1e30f };
        glm::quat LastSentRotation{ 0.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 LastSentScale{ 1e30f };
        double LastSendTime = -1.0;
        std::deque<NetworkSnapshot> Buffer; // the states received on the client (time-ordered)
    };
}
