#pragma once

#include "Core/Audio/AudioRandomContainer.h"
#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

// Sound Cue (.cqsoundcue, Unreal Sound Cue): a node graph produces a sound on every play (Random, Mixer, Modulator, Delay
// ...). Assigned to an Audio Source's Clip slot.
namespace Conqueror::SoundCues
{
    constexpr const char* Extension = ".cqsoundcue";
    constexpr const char* Kind = "SoundCue";

    // Next sound: the first clip without delay plays on the source, the others become one-shot sounds. false: no clip to
    // play on the source
    CQ_API bool Next(const std::string& path, uint64_t owner, AudioRandomContainers::Pick& out);
    // Delayed clips (every frame)
    CQ_API void UpdatePending(float dt);
    CQ_API void Reset();
}
