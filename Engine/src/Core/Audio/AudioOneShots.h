#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

namespace Conqueror
{
    // Fire-and-forget sounds (effects, UI, footsteps): the same sound may play overlapping and is deleted by
    // itself when done. Short files are decoded once and shared in miniaudio's resource manager; the output goes
    // to a mixer group.
    class CQ_API AudioOneShots
    {
    public:
        static constexpr int MaxVoices = 64;      // if exceeded, the oldest sound is cut

        // path: an absolute file or one relative to the working folder. Returns: a handle (0: could
        // not play)
        static uint32_t Play(const std::string& path, float volume = 1.0f, float pitch = 1.0f, float pan = 0.0f,
                             const std::string& group = "SFX");
        // positioned in 3D (attenuates with the distance to the listener)
        static uint32_t PlayAt(const std::string& path, const glm::vec3& position, float volume = 1.0f, float pitch = 1.0f,
                               const std::string& group = "SFX", float minDistance = 1.0f, float maxDistance = 50.0f);
        static bool IsPlaying(uint32_t handle);
        static void Stop(uint32_t handle);
        static void StopAll();
        static int GetActiveCount();

        // Clean up finished sounds (the game loop calls it every frame)
        static void Update();
        // Before the audio engine shuts down
        static void Shutdown();
    };
}
