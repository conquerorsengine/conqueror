#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Interactive music (Godot 4.3 AudioStreamPlaylist / AudioStreamSynchronized / AudioStreamInteractive; Unity has no built-in counterpart,
// FMOD / Wwise is needed; in Unreal it is set up by hand with Quartz + MetaSounds). Three assets go into an Audio Source's Clip slot:
//   Playlist      segments one after another (also shuffled), at the end the previous segment fades out over Fade Time (tail), loop
//   Synchronized  layers at the same time, together with sample accuracy; each layer's volume is changed from scripts (vertical layering)
//   Interactive   clips + a transition table: immediately / on the next beat / on the next bar / at the end, from the same position or the start, disabled /
//                 fade-in / fade-out / cross / automatic transition (in beats), a filler clip, holding the previous clip and returning to it, automatic advance
// A clip may be another music asset too (nested: a clip of the interactive music is a synced layered segment). The timing is scheduled on miniaudio's
// engine clock (start / stop / fade with sample accuracy), it is not bound to the game frame.
namespace Conqueror
{
    class Scene;
    struct AudioSourceComponent;
    namespace Scripting { class NativeRegistry; }

    struct MusicClip
    {
        std::string Stream;       // a sound file or another music asset (project-relative)
        float Bpm = 0.0f;         // beats per minute (0: unknown; beat-based transitions count 120)
        int BeatCount = 0;        // > 0: the musical length (beats); what comes after this point is the tail that fades out in a transition
        int BarBeats = 4;         // beats per bar
        bool Loop = false;        // the file wraps to the start at its own end
        float VolumeDb = 0.0f;    // Synchronized: the layer's initial volume
    };

    struct MusicInteractiveClip
    {
        std::string Name = "Clip";
        MusicClip Clip;
        int AutoAdvance = 0;      // 0 Disabled, 1 Enabled (Next Clip), 2 Return To Hold
        int NextClip = -1;
    };

    struct MusicTransition
    {
        int From = -1, To = -1;   // clip index, -1: Any
        int FromTime = 0;         // 0 Immediate, 1 Next Beat, 2 Next Bar, 3 End
        int ToTime = 1;           // 0 Same Position, 1 Start
        int FadeMode = 4;         // 0 Disabled, 1 Fade In, 2 Fade Out, 3 Cross, 4 Automatic (to the same position: cross, otherwise fade)
        float FadeBeats = 1.0f;
        bool UseFiller = false;   // the filler clip first, the target when it ends
        int FillerClip = -1;
        bool HoldPrevious = false;// the previous clip is held: Return To Hold goes back to where it left off
    };

    struct MusicAsset
    {
        enum class Type { Playlist = 0, Synchronized, Interactive };
        Type Kind = Type::Playlist;
        std::vector<MusicClip> Clips;                    // Playlist: the segments, Synchronized: the layers
        bool Shuffle = false;                            // Playlist
        bool Loop = true;                                // Playlist: back to the start after the last segment
        float FadeTime = 0.3f;                           // Playlist: the fade-out time of the finished segment (s)
        std::vector<MusicInteractiveClip> InteractiveClips;
        std::vector<MusicTransition> Transitions;
        int InitialClip = 0;
    };

    namespace InteractiveMusic
    {
        constexpr const char* PlaylistExtension = ".cqmusicplaylist";
        constexpr const char* SynchronizedExtension = ".cqmusicsync";
        constexpr const char* InteractiveExtension = ".cqmusicinteractive";

        CQ_API bool IsAsset(const std::string& path);
        CQ_API bool Load(const std::string& path, MusicAsset& out);
        CQ_API bool Save(const std::string& path, const MusicAsset& asset);
        CQ_API const char* TypeName(MusicAsset::Type type);

        // An Audio Source with a music asset in its Clip slot (Scene::UpdateAudioSystem every
        // frame)
        void UpdateSource(Scene& scene, uint32_t entity, AudioSourceComponent& source, const glm::vec3& position, float gain, bool runtime,
                          uint32_t routingGeneration);
        CQ_API bool Play(Scene& scene, uint32_t entity);
        CQ_API void Stop(Scene& scene, uint32_t entity);
        CQ_API bool IsPlaying(Scene& scene, uint32_t entity);
        // Interactive: switch to a clip (name or index; Godot switch_to_clip_by_name /
        // switch_to_clip)
        CQ_API bool SwitchToClip(Scene& scene, uint32_t entity, const std::string& clip);
        CQ_API std::string GetCurrentClip(Scene& scene, uint32_t entity);
        // Synchronized: layer volume (Godot set_sync_stream_volume); if nested, the layers of the
        // playing clip
        CQ_API bool SetLayerVolume(Scene& scene, uint32_t entity, int layer, float volumeDb);
        // The position of the playing clip / segment (s)
        CQ_API float GetPosition(Scene& scene, uint32_t entity);
        CQ_API void StopAll(Scene& scene);
        // The players of deleted sources or sources whose clip changed
        void Prune(Scene& scene);

        // Editor preview (independent of the scene, to Master)
        CQ_API bool PreviewPlay(const std::string& path);
        CQ_API void PreviewStop();
        CQ_API bool PreviewIsPlaying();
        CQ_API bool PreviewSwitch(const std::string& clip);
        CQ_API std::string PreviewCurrentClip();
        CQ_API bool PreviewSetLayerVolume(int layer, float volumeDb);
        CQ_API void UpdatePreview();
        CQ_API void Shutdown();
    }
}
