#pragma once

#include "Core/Base/Base.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <string>

// Visual Effect (Unity VFX Graph): a .cqvfx node graph (Spawn -> Initialize Particle -> Update Particle -> Output Particle)
// simulated on the GPU with compute shaders; hundreds of thousands of particles. Drawn with the Particle System's shader (soft
// particles, TAA reactive mask). Plays in the editor too.
namespace Conqueror
{
    class Scene;

    struct VisualEffectComponent
    {
        std::string Asset;                    // .cqvfx
        bool Playing = true;                  // Play / Stop (spawning stops, the existing ones live out their lifetime)
        float PlayRate = 1.0f;
        int Seed = 0;
        // Bilgi
        int Systems = 0;
        int Capacity = 0;
    };

    namespace VisualEffects
    {
        constexpr const char* Kind = "VFXGraph";
        constexpr const char* Extension = ".cqvfx";
        // Simulation (every frame in the editor and in the game)
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void Render(Scene& scene);
        // Delete the particles, start over
        CQ_API void Reinit(Scene& scene, entt::entity entity);
        // Number of particles spawned this frame (info / test)
        CQ_API uint64_t SpawnedTotal(Scene& scene, entt::entity entity);
    }

    void RegisterVisualEffectComponents();
}
