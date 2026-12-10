#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

namespace Conqueror
{
    enum class RecordingFormat : int
    {
        MP4 = 0,       // MPEG-4 (ffmpeg)
        WebM,          // VP9 (ffmpeg)
        GIF,           // GIF with a palette (ffmpeg)
        PNGSequence    // no ffmpeg needed
    };

    struct RecorderSettings
    {
        RecordingFormat Format = RecordingFormat::MP4;
        int FrameRate = 30;
        float Quality = 0.85f;          // 0..1
        float ResolutionScale = 1.0f;   // 0.25..1 (only in the ffmpeg formats)
        // The exact output resolution (Unity Recorder "Output Resolution"): if both are > 0 this size instead of ResolutionScale; if
        // the ratio differs the image is fitted, the edges black (letterbox / pillarbox)
        int OutputWidth = 0;
        int OutputHeight = 0;
        // The game's sound (the mixed sound going to the speakers) is added to the video (MP4: AAC, WebM: Opus); audio.wav in a PNG
        // sequence, no sound in GIF. Not recorded with Fixed Time Step on, since the sound flows in real time
        bool RecordAudio = true;
        float MaxDuration = 0.0f;       // seconds, 0 = unlimited
        bool StartWithPlay = false;
        bool StopWithPlay = true;
        // Offline recording (Unreal Movie Render Queue / Unity Recorder "Fixed"): the game advances exactly 1 /
        // FrameRate every frame and every frame is written once; the image is smooth independently of the machine
        // speed (the sound does not match real time)
        bool FixedTimeStep = false;
        std::string OutputDirectory;    // empty: <project>/Recordings
    };

    // Records the game view (or any GL texture) at a fixed frame rate.
    // Encoding / disk writes are done on a background thread.
    class CQ_API Recorder
    {
    public:
        static RecorderSettings& Settings();

        static bool Start(uint32_t width, uint32_t height);
        // Stops the recording: capturing frames ends at once, finishing the video file (closing ffmpeg, adding the sound) continues in the
        // background (385)
        static void Stop();
        // Waits until the file of the last recording finished in the background is ready (tests, editor shutdown,
        // a new recording)
        static void WaitForPendingSave();
        static bool IsSaving();
        static bool IsRecording();

        // Called every frame: reads the texture and queues it if needed
        static void SubmitFrame(uint32_t textureID, uint32_t width, uint32_t height, float deltaSeconds);

        static float GetElapsedSeconds();
        static uint32_t GetFrameCount();
        static const std::string& GetCurrentOutput();
        static std::string GetLastOutput();
        static std::string GetLastError();
        // Is ffmpeg available (waits for the probe to finish if needed: for the format choice when
        // a recording starts)
        static bool IsFFmpegAvailable();
        // 385 / 393: the ffmpeg probe is started in the background (when the editor opens); the UI reads the state without waiting: -1
        // running, 0 missing, 1 present. The probe (ffmpeg -version and -encoders, two processes) used to run on the main thread the
        // first time Record was pressed or Record's drop-down was first opened, and the editor froze for close to half a second
        static void StartFFmpegProbe();
        static int FFmpegProbeState();
        // The ffmpeg used: CQ_FFMPEG, the Tools/ffmpeg that comes with the engine, a downloaded copy in the user
        // folder or PATH
        static std::string FFmpegPath();
        // The sound captured during the recording (seconds), tests / UI
        static float GetAudioSeconds();
    };
}
