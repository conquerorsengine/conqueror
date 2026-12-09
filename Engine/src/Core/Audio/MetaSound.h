#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

// MetaSounds (Unreal): a .cqmetasound node graph produces the sound sample by sample (it does not play a file): Oscillator,
// Envelope (ADSR), Filter, Mixer, Delay, Input (a parameter changed from a script) -> Output. It runs on the audio thread as a
// miniaudio data source, is positioned in 3D and goes to a mixer group.
namespace Conqueror
{
    class Scene;
    namespace Scripting { class NativeRegistry; }

    struct MetaSoundSourceComponent
    {
        std::string Asset;                    // .cqmetasound
        bool PlayOnAwake = true;
        float Volume = 1.0f;
        bool Spatialize = true;
        float MinDistance = 1.0f;
        float MaxDistance = 50.0f;
        std::string Group = "SFX";            // the Audio Mixer group (Master if missing)
        // Info
        bool Playing = false;
        float PeakLevel = 0.0f;               // peak of the last audio block
        bool AutoStarted = false;             // Play On Awake done in this session
    };

    namespace MetaSounds
    {
        constexpr const char* Kind = "MetaSound";
        constexpr const char* Extension = ".cqmetasound";
        // Every frame in the game: play / position / end
        CQ_API void Update(Scene& scene);
        CQ_API void StopAll(Scene& scene);
        CQ_API bool Play(Scene& scene, uint32_t entity);
        CQ_API void Stop(Scene& scene, uint32_t entity);
        CQ_API bool SetFloat(Scene& scene, uint32_t entity, const std::string& name, float value);
        void RegisterNatives(Scripting::NativeRegistry* vm);
    }

    void RegisterMetaSoundComponents();
}
