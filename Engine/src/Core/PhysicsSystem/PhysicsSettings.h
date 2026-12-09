#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string>

namespace YAML
{
    class Emitter;
    class Node;
}

namespace Conqueror
{
    // The 3D physics engine back end (Project Settings > Physics)
    enum class PhysicsBackend3D : int
    {
        Jolt = 0,   // default: game physics (characters, joints, triggers)
        MuJoCo = 1  // DeepMind MuJoCo: precise multi-body dynamics (loaded at run time)
    };

    enum class MuJoCoIntegrator : int { Euler = 0, RK4, Implicit, ImplicitFast };

    // Project-wide physics settings (kept under "Physics" in the .cqproj)
    struct CQ_API PhysicsSettings
    {
        static constexpr int MaxLayers = 32;

        PhysicsBackend3D Backend = PhysicsBackend3D::Jolt;
        glm::vec3 Gravity{ 0.0f, -9.81f, 0.0f };
        glm::vec2 Gravity2D{ 0.0f, -9.81f };

        float FixedTimestep = 1.0f / 60.0f;  // seconds
        int MaxSubSteps = 8;                 // the maximum fixed steps per frame (prevents blow-ups on slow frames)
        int CollisionSteps = 1;              // Jolt: collision sub-steps per step
        int VelocityIterations = 10;
        int PositionIterations = 2;
        bool Interpolation = true;           // smooth the visual transforms between fixed steps

        float DefaultFriction = 0.6f;
        float DefaultRestitution = 0.0f;
        float SleepThreshold = 0.05f;        // m/s
        bool QueriesHitTriggers = true;
        bool AutoSyncTransforms = true;      // carry the scripts' position changes over to the bodies

        // Layer collision matrix: CollisionMatrix[i] bit j => layers i and j collide
        std::array<uint32_t, MaxLayers> CollisionMatrix{};

        // MuJoCo
        std::string MuJoCoLibraryPath;       // searched in the standard locations if empty
        MuJoCoIntegrator Integrator = MuJoCoIntegrator::ImplicitFast;
        int MuJoCoIterations = 50;
        float MuJoCoTimestepScale = 1.0f;     // MuJoCo inner step = FixedTimestep * scale

        PhysicsSettings() { CollisionMatrix.fill(0xFFFFFFFFu); }

        bool LayersCollide(int a, int b) const
        {
            if (a < 0 || a >= MaxLayers || b < 0 || b >= MaxLayers)
                return true;
            return (CollisionMatrix[(size_t)a] >> b) & 1u;
        }
        void SetLayersCollide(int a, int b, bool collide)
        {
            if (a < 0 || a >= MaxLayers || b < 0 || b >= MaxLayers)
                return;
            if (collide)
            {
                CollisionMatrix[(size_t)a] |= 1u << b;
                CollisionMatrix[(size_t)b] |= 1u << a;
            }
            else
            {
                CollisionMatrix[(size_t)a] &= ~(1u << b);
                CollisionMatrix[(size_t)b] &= ~(1u << a);
            }
        }

        // The active project settings (the defaults without a project)
        static PhysicsSettings& Get();

        void Serialize(YAML::Emitter& out) const;
        void Deserialize(const YAML::Node& node);
    };

    CQ_API const char* PhysicsBackendName(PhysicsBackend3D backend);
}
