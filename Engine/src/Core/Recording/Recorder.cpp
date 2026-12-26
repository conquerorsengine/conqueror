#include "Recorder.h"
#include "Core/Utils/Threads.h"
#include "Core/Logging/Log.h"
#include "Core/Project/Project.h"
#include "Core/Utils/ProcessRunner.h"
#include "Core/Time/TimeManager.h"
#include "Core/Audio/AudioEngine.h"
#include "Core/Utils/Platform.h"

#include <glad/glad.h>
#include "stb_image_write.h"
#include <stb_image_resize2.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>
#include <vector>

namespace Conqueror
{
    namespace
    {
        struct Frame
        {
            std::vector<uint8_t> Pixels;
            uint32_t Index = 0;
        };

        // 384: one recording's encoder side (its ffmpeg, the writer thread and its queue). A stopped recording keeps its own session while
        // it is finished in the background, so the next recording starts at once: pressing Record shortly after stopping used to wait on
        // the main thread for the previous file to be closed and its sound merged (the editor froze for 0.2-0.5 s)
        struct Session
        {
            RecordingFormat Format = RecordingFormat::MP4;
            uint32_t Width = 0, Height = 0;       // encoder size (even)
            uint32_t OutWidth = 0, OutHeight = 0; // size of the pictures of a PNG sequence (ffmpeg scales the other formats itself)
            std::string Output;
            std::unique_ptr<ProcessRunner> FFmpeg;
            std::thread Worker;
            std::mutex Mutex;
            std::condition_variable Cv;
            std::deque<Frame> Queue;
            bool StopWorker = false;
            std::string Error;                    // set by the writer thread (under Mutex)
        };

        struct RecorderState
        {
            RecorderSettings Settings;
            std::atomic<bool> Recording{ false };
            uint32_t Width = 0, Height = 0;       // encoder size (even)
            uint32_t SourceWidth = 0, SourceHeight = 0;
            float Elapsed = 0.0f;
            float Accumulator = 0.0f;
            uint32_t Frames = 0;
            std::string Output;
            std::string LastOutput;
            std::string LastError;
            std::shared_ptr<Session> Cur;         // the recording in progress
            std::vector<uint8_t> Scratch;
            std::atomic<int> FFmpegAvailable{ -1 };   // the result of the probe (the writes complete before it)
            std::once_flag ProbeOnce;
            std::thread ProbeThread;
            std::mutex ProbeMutex;
            std::condition_variable ProbeCv;
            std::string H264Encoder;              // "libx264" / "libopenh264" / empty (falls back to MPEG-4 Part 2)
            bool Fixed = false;                   // this recording is fixed-step (offline)
            float PreviousStep = 0.0f;            // the fixed step that was active before the recording (0: real time)
            std::string FFmpegExe;                // the ffmpeg found (unquoted)
            // Audio (249): a WAV (16-bit PCM) is written during the recording, merged with the
            // video at the end
            bool Audio = false;
            uint32_t AudioChannels = 0, AudioRate = 0;
            uint64_t AudioFrames = 0;
            std::FILE* AudioFile = nullptr;
            std::string AudioPath;
            std::vector<float> AudioBuffer;
            // 385: finishing the recording (closing ffmpeg, merging the audio) in the background; LastOutput / LastError are written from
            // those threads too. 384: several can run at once (a new recording does not wait for the previous one's)
            struct Finalizer
            {
                std::thread Thread;
                std::shared_ptr<std::atomic<bool>> Done;
            };
            std::vector<Finalizer> Finalizers;
            std::mutex FinalizerMutex;
            std::atomic<int> Saving{ 0 };
            std::mutex TextMutex;
            ~RecorderState()
            {
                std::lock_guard<std::mutex> lock(FinalizerMutex);
                for (auto& f : Finalizers)
                    if (f.Thread.joinable())
                        f.Thread.join();
            }
        };

        // A picture of a PNG sequence in the output size, as ffmpeg does it for the videos: fitted keeping the ratio, the remaining edges black
        std::vector<uint8_t> FitPicture(const std::vector<uint8_t>& pixels, uint32_t width, uint32_t height, uint32_t outWidth, uint32_t outHeight)
        {
            const double scale = std::min((double)outWidth / width, (double)outHeight / height);
            const uint32_t w = std::clamp((uint32_t)std::lround(width * scale), 1u, outWidth), h = std::clamp((uint32_t)std::lround(height * scale), 1u, outHeight);
            std::vector<uint8_t> out((size_t)outWidth * outHeight * 4);
            for (size_t i = 3; i < out.size(); i += 4)
                out[i] = 255;
            // Four plain channels: the view's alpha must not weight the colours
            stbir_resize(pixels.data(), (int)width, (int)height, 0, &out[((size_t)((outHeight - h) / 2) * outWidth + (outWidth - w) / 2) * 4], (int)w, (int)h,
                         (int)(outWidth * 4), STBIR_4CHANNEL, STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP, STBIR_FILTER_DEFAULT);
            return out;
        }

        RecorderState& S()
        {
            static RecorderState s;
            return s;
        }

        std::string Timestamp()
        {
            std::time_t t = std::time(nullptr);
            char buf[32];
            std::strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", std::localtime(&t));
            return buf;
        }

        std::string Quote(const std::string& s);

        // 16-bit PCM WAV: the header now, the sizes at the end
        void WriteWavHeader(std::FILE* f, uint32_t channels, uint32_t rate, uint32_t dataBytes)
        {
            auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
            auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
            std::fseek(f, 0, SEEK_SET);
            std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVE", 1, 4, f);
            std::fwrite("fmt ", 1, 4, f); u32(16); u16(1); u16((uint16_t)channels); u32(rate); u32(rate * channels * 2); u16((uint16_t)(channels * 2)); u16(16);
            std::fwrite("data", 1, 4, f); u32(dataBytes);
        }

        void DrainAudio()
        {
            auto& s = S();
            if (!s.Audio || !s.AudioFile || !AudioEngine::IsInitialized())
                return;
            const size_t chunk = 4096;
            s.AudioBuffer.resize(chunk * s.AudioChannels);
            std::vector<int16_t> pcm(chunk * s.AudioChannels);
            for (;;)
            {
                const size_t n = AudioEngine::Get().ReadCapture(s.AudioBuffer.data(), chunk);
                if (n == 0)
                    break;
                for (size_t i = 0; i < n * s.AudioChannels; ++i)
                    pcm[i] = (int16_t)std::lround(std::clamp(s.AudioBuffer[i], -1.0f, 1.0f) * 32767.0f);
                std::fwrite(pcm.data(), sizeof(int16_t), n * s.AudioChannels, s.AudioFile);
                s.AudioFrames += n;
            }
        }

        std::string Quote(const std::string& s)
        {
#ifdef _WIN32
            return "\"" + s + "\"";
#else
            std::string out = "'";
            for (char c : s)
            {
                if (c == '\'') out += "'\\''";
                else out += c;
            }
            return out + "'";
#endif
        }

        void WorkerLoop(Session& ss)
        {
            for (;;)
            {
                Frame frame;
                {
                    std::unique_lock<std::mutex> lock(ss.Mutex);
                    ss.Cv.wait(lock, [&] { return ss.StopWorker || !ss.Queue.empty(); });
                    if (ss.Queue.empty() && ss.StopWorker)
                        break;
                    frame = std::move(ss.Queue.front());
                    ss.Queue.pop_front();
                }
                ss.Cv.notify_all();

                if (ss.Format == RecordingFormat::PNGSequence)
                {
                    char name[64];
                    snprintf(name, sizeof(name), "frame_%06u.png", frame.Index);
                    std::string path = (std::filesystem::path(ss.Output) / name).string();
                    // GL rows go bottom to top: the rows are flipped here. stb's write-flip flag applies to the whole process (not
                    // thread-local): during a recording, PNGs written on the main thread (screenshots, thumbnails, atlases) were flipped a
                    // second time by the flag this worker set and saved upside down
                    const size_t stride = (size_t)ss.Width * 4;
                    std::vector<uint8_t> upright(frame.Pixels.size());
                    for (uint32_t y = 0; y < ss.Height; ++y)
                        std::memcpy(&upright[(size_t)y * stride], &frame.Pixels[(size_t)(ss.Height - 1 - y) * stride], stride);
                    if (ss.OutWidth != ss.Width || ss.OutHeight != ss.Height)
                        upright = FitPicture(upright, ss.Width, ss.Height, ss.OutWidth, ss.OutHeight);
                    stbi_write_png(path.c_str(), (int)ss.OutWidth, (int)ss.OutHeight, 4, upright.data(), (int)(ss.OutWidth * 4));
                }
                else if (ss.FFmpeg)
                {
                    std::string data(reinterpret_cast<const char*>(frame.Pixels.data()), frame.Pixels.size());
                    if (!ss.FFmpeg->WriteInput(data))
                    {
                        std::lock_guard<std::mutex> lock(ss.Mutex);
                        ss.Error = "ffmpeg stopped accepting frames";
                    }
                    std::string out = ss.FFmpeg->ReadAvailable();
                    if (!out.empty())
                        CQ_CORE_WARN("[Recorder] ffmpeg: {0}", out);
                }
            }
        }
    }

    RecorderSettings& Recorder::Settings() { return S().Settings; }
    bool Recorder::IsRecording() { return S().Recording.load(); }
    float Recorder::GetElapsedSeconds() { return S().Elapsed; }
    uint32_t Recorder::GetFrameCount() { return S().Frames; }
    const std::string& Recorder::GetCurrentOutput() { return S().Output; }
    std::string Recorder::GetLastOutput() { std::lock_guard<std::mutex> lock(S().TextMutex); return S().LastOutput; }
    std::string Recorder::GetLastError() { std::lock_guard<std::mutex> lock(S().TextMutex); return S().LastError; }
    bool Recorder::IsSaving() { return S().Saving.load() > 0; }

    void Recorder::WaitForPendingSave()
    {
        auto& s = S();
        std::vector<RecorderState::Finalizer> pending;
        {
            std::lock_guard<std::mutex> lock(s.FinalizerMutex);
            pending.swap(s.Finalizers);
        }
        for (auto& f : pending)
            if (f.Thread.joinable())
                f.Thread.join();
    }
    float Recorder::GetAudioSeconds() { return S().AudioRate ? (float)((double)S().AudioFrames / S().AudioRate) : 0.0f; }

    std::string Recorder::FFmpegPath()
    {
        namespace fs = std::filesystem;
#ifdef _WIN32
        const char* exe = "ffmpeg.exe";
#else
        const char* exe = "ffmpeg";
#endif
        std::error_code ec;
        if (const char* env = std::getenv("CQ_FFMPEG"); env && env[0] && fs::exists(env, ec))
            return env;
        // The copy that comes with the engine (the Tools/FFmpeg/fetch-ffmpeg script or the release package puts it here) and the
        // one downloaded into the user folder
        const fs::path candidates[] = {
            fs::current_path() / "Tools" / "ffmpeg" / exe,
            fs::current_path() / exe,
            fs::path(Platform::GetUserAppDataDirectory()) / "ConquerorEngine" / "ffmpeg" / exe,
        };
        for (const auto& c : candidates)
            if (!c.empty() && fs::exists(c, ec))
                return c.string();
        return "ffmpeg";   // PATH
    }

    namespace
    {
        // The ffmpeg probe (on a background thread): the path found, availability and the best H.264 encoder
        void RunFFmpegProbe(RecorderState& s)
        {
            ProcessRunner probe;
            bool ok = false;
            s.FFmpegExe = Recorder::FFmpegPath();
            if (probe.Start(Quote(s.FFmpegExe) + " -hide_banner -version", std::filesystem::current_path()))
            {
                std::string out;
                for (int i = 0; i < 300 && probe.IsRunning(); ++i)
                {
                    out += probe.ReadAvailable();
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                out += probe.ReadAvailable();
                ok = probe.GetExitCode() == 0 && out.find("ffmpeg") != std::string::npos;
            }
            // The best H.264 encoder (Fedora's ffmpeg-free has no libx264 but has OpenH264)
            if (ok)
            {
                ProcessRunner enc;
                if (enc.Start(Quote(s.FFmpegExe) + " -hide_banner -encoders", std::filesystem::current_path()))
                {
                    std::string list;
                    for (int i = 0; i < 400 && enc.IsRunning(); ++i)
                    {
                        list += enc.ReadAvailable();
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    }
                    list += enc.ReadAvailable();
                    if (list.find(" libx264 ") != std::string::npos)
                        s.H264Encoder = "libx264";
                    else if (list.find(" libopenh264 ") != std::string::npos)
                        s.H264Encoder = "libopenh264";
                }
            }
            {
                std::lock_guard<std::mutex> lock(s.ProbeMutex);
                s.FFmpegAvailable.store(ok ? 1 : 0, std::memory_order_release);
            }
            s.ProbeCv.notify_all();
        }
    }

    void Recorder::StartFFmpegProbe()
    {
        auto& s = S();
        std::call_once(s.ProbeOnce, [&s] {
            if constexpr (Threads::Available)
            {
                s.ProbeThread = std::thread([&s] { RunFFmpegProbe(s); });
                s.ProbeThread.detach();
            }
            else
                RunFFmpegProbe(s);
        });
    }

    int Recorder::FFmpegProbeState()
    {
        StartFFmpegProbe();
        return S().FFmpegAvailable.load(std::memory_order_acquire);
    }

    bool Recorder::IsFFmpegAvailable()
    {
        auto& s = S();
        StartFFmpegProbe();
        if (s.FFmpegAvailable.load(std::memory_order_acquire) < 0)
        {
            std::unique_lock<std::mutex> lock(s.ProbeMutex);
            s.ProbeCv.wait(lock, [&s] { return s.FFmpegAvailable.load(std::memory_order_acquire) >= 0; });
        }
        return s.FFmpegAvailable.load(std::memory_order_acquire) == 1;
    }

    bool Recorder::Start(uint32_t width, uint32_t height)
    {
        if constexpr (!Threads::Available)
        {
            CQ_CORE_WARN("[Recorder] Video recording needs background threads and is not available in this build");
            return false;
        }
        auto& s = S();
        if (s.Recording || width < 2 || height < 2)
            return false;
        // 384: the previous recording is finished in the background with its own session (no wait here); only the finished threads are
        // collected
        {
            std::lock_guard<std::mutex> lock(s.FinalizerMutex);
            for (auto& f : s.Finalizers)
                if (f.Done->load() && f.Thread.joinable())
                    f.Thread.join();
            s.Finalizers.erase(std::remove_if(s.Finalizers.begin(), s.Finalizers.end(), [](const RecorderState::Finalizer& f) { return !f.Thread.joinable(); }),
                               s.Finalizers.end());
        }
        auto session = std::make_shared<Session>();
        {
            std::lock_guard<std::mutex> lock(s.TextMutex);
            s.LastError.clear();
        }

        auto& cfg = s.Settings;
        cfg.FrameRate = std::clamp(cfg.FrameRate, 1, 240);
        if (cfg.Format != RecordingFormat::PNGSequence && !IsFFmpegAvailable())
        {
            {
                std::lock_guard<std::mutex> lock(s.TextMutex);
                s.LastError = "ffmpeg not found: falling back to PNG sequence";
            }
            CQ_CORE_WARN("[Recorder] ffmpeg not found: falling back to PNG sequence");
            cfg.Format = RecordingFormat::PNGSequence;
        }

        std::filesystem::path dir = cfg.OutputDirectory;
        if (dir.empty())
        {
            auto project = Project::GetActiveProjectDirectory();
            dir = project.empty() ? std::filesystem::current_path() / "Recordings" : project / "Recordings";
        }
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);

        s.SourceWidth = width;
        s.SourceHeight = height;
        s.Width = width & ~1u;   // encoders want even sizes
        s.Height = height & ~1u;
        std::string base = "Recording_" + Timestamp();
        const char* ext = cfg.Format == RecordingFormat::PNGSequence ? "" : cfg.Format == RecordingFormat::WebM ? ".webm" : cfg.Format == RecordingFormat::GIF ? ".gif" : ".mp4";
        // 384: two recordings in the same second (Record pressed again right after stopping) get different names; the previous one may
        // still be being finished under its name
        for (int n = 2; std::filesystem::exists(dir / (base + ext), ec) && n < 1000; ++n)
            base = "Recording_" + Timestamp() + "_" + std::to_string(n);

        // The size of the video or of the pictures: the exact output resolution, else the view's size times Resolution Scale
        const bool exactSize = cfg.OutputWidth > 0 && cfg.OutputHeight > 0;
        const int outW = exactSize ? std::clamp(cfg.OutputWidth, 2, 8192) & ~1 : std::max(2, (int)((float)s.Width * std::clamp(cfg.ResolutionScale, 0.1f, 1.0f))) & ~1;
        const int outH = exactSize ? std::clamp(cfg.OutputHeight, 2, 8192) & ~1 : std::max(2, (int)((float)s.Height * std::clamp(cfg.ResolutionScale, 0.1f, 1.0f))) & ~1;

        if (cfg.Format == RecordingFormat::PNGSequence)
        {
            s.Output = (dir / base).string();
            std::filesystem::create_directories(s.Output, ec);
        }
        else
        {
            s.Output = (dir / (base + ext)).string();
            std::string filters = "vflip";
            if (exactSize)
            {
                // The exact output resolution: fitted keeping the ratio, the remaining edges black
                const std::string w = std::to_string(outW), h = std::to_string(outH);
                filters += ",scale=" + w + ":" + h + ":flags=lanczos:force_original_aspect_ratio=decrease,pad=" + w + ":" + h + ":(ow-iw)/2:(oh-ih)/2:color=black";
            }
            else if (outW != (int)s.Width || outH != (int)s.Height)
                filters += ",scale=" + std::to_string(outW) + ":" + std::to_string(outH) + ":flags=lanczos";

            std::string codec;
            float q = std::clamp(cfg.Quality, 0.0f, 1.0f);
            if (cfg.Format == RecordingFormat::MP4)
            {
                if (s.H264Encoder == "libx264")
                {
                    const int crf = 14 + (int)((1.0f - q) * 20.0f);   // 14 (nearly lossless) .. 34
                    codec = "-c:v libx264 -preset medium -crf " + std::to_string(crf) + " -pix_fmt yuv420p -movflags +faststart";
                }
                else if (s.H264Encoder == "libopenh264")
                {
                    // Bit rate: pixels x frames x quality (1080p30, quality 0.85: ~14 Mbit/s)
                    const double bpp = 0.03 + 0.2 * q;
                    const long long rate = (long long)((double)outW * outH * cfg.FrameRate * bpp);
                    codec = "-c:v libopenh264 -b:v " + std::to_string(std::max(rate, 500000LL)) + " -allow_skip_frames 0 -pix_fmt yuv420p -movflags +faststart";
                }
                else
                {
                    int qscale = 2 + (int)((1.0f - q) * 12.0f); // 2 (best) .. 14
                    codec = "-c:v mpeg4 -q:v " + std::to_string(qscale) + " -pix_fmt yuv420p";
                }
            }
            else if (cfg.Format == RecordingFormat::WebM)
            {
                int crf = 15 + (int)((1.0f - q) * 35.0f);
                codec = "-c:v libvpx-vp9 -b:v 0 -crf " + std::to_string(crf) + " -deadline realtime -cpu-used 8 -row-mt 1 -pix_fmt yuv420p";
            }
            else
            {
                filters += ",split[a][b];[a]palettegen=stats_mode=diff[p];[b][p]paletteuse=dither=bayer";
                codec = "";
            }

            std::string cmd = Quote(s.FFmpegExe) + " -y -hide_banner -loglevel error -f rawvideo -pix_fmt rgba -s "
                + std::to_string(s.Width) + "x" + std::to_string(s.Height) + " -r " + std::to_string(cfg.FrameRate)
                + " -i - -vf " + Quote(filters) + " " + codec + " " + Quote(s.Output);
            session->FFmpeg = std::make_unique<ProcessRunner>();
            if (!session->FFmpeg->Start(cmd, dir))
            {
                std::lock_guard<std::mutex> lock(s.TextMutex);
                s.LastError = "failed to start ffmpeg";
                return false;
            }
        }
        session->Format = cfg.Format;
        session->Width = s.Width;
        session->Height = s.Height;
        session->OutWidth = (uint32_t)outW;
        session->OutHeight = (uint32_t)outH;
        session->Output = s.Output;

        s.Elapsed = 0.0f;
        s.Accumulator = 1.0f / (float)cfg.FrameRate; // the first frame at once
        s.Frames = 0;
        // Offline recording: the game advances by exactly one video frame every frame
        s.Fixed = cfg.FixedTimeStep;
        if (s.Fixed)
        {
            s.PreviousStep = TimeManager::GetCaptureDeltaTime();
            TimeManager::SetCaptureDeltaTime(1.0f / (float)cfg.FrameRate);
        }

        // Audio: none in GIF; in a fixed-step recording the audio flows in real time, so it does
        // not line up with the image
        s.Audio = false;
        s.AudioFrames = 0;
        s.AudioRate = 0;
        if (cfg.RecordAudio && cfg.Format != RecordingFormat::GIF && !s.Fixed && AudioEngine::IsInitialized()
            && AudioEngine::Get().BeginCapture(s.AudioChannels, s.AudioRate))
        {
            s.AudioPath = cfg.Format == RecordingFormat::PNGSequence ? (std::filesystem::path(s.Output) / "audio.wav").string() : s.Output + ".audio.wav";
            s.AudioFile = std::fopen(s.AudioPath.c_str(), "wb");
            if (s.AudioFile)
            {
                WriteWavHeader(s.AudioFile, s.AudioChannels, s.AudioRate, 0);
                s.Audio = true;
            }
            else
                AudioEngine::Get().EndCapture();
        }

        session->Worker = std::thread([session] { WorkerLoop(*session); });
        s.Cur = session;
        s.Recording = true;
        CQ_CORE_INFO("[Recorder] Recording to {0} ({1}x{2} @ {3} fps)", s.Output, outW, outH, cfg.FrameRate);
        return true;
    }

    void Recorder::Stop()
    {
        auto& s = S();
        if (!s.Recording)
            return;
        s.Recording = false;
        if (s.Fixed)
        {
            // Back to the step that was active before (fixed_step in a test); real time otherwise
            TimeManager::SetCaptureDeltaTime(s.PreviousStep);
            s.Fixed = false;
        }
        std::shared_ptr<Session> session = std::move(s.Cur);
        if (session)
        {
            {
                std::lock_guard<std::mutex> lock(session->Mutex);
                session->StopWorker = true;
            }
            session->Cv.notify_all();
        }

        // Close the audio (WAV sizes), it will be merged when the image file is finished
        bool muxAudio = false;
        std::string audioPath;
        if (s.Audio)
        {
            DrainAudio();
            if (AudioEngine::IsInitialized())
                AudioEngine::Get().EndCapture();
            const uint32_t bytes = (uint32_t)std::min<uint64_t>(s.AudioFrames * s.AudioChannels * 2, 0xFFFFFFF0u);
            WriteWavHeader(s.AudioFile, s.AudioChannels, s.AudioRate, bytes);
            std::fclose(s.AudioFile);
            s.AudioFile = nullptr;
            s.Audio = false;
            audioPath = s.AudioPath;
            muxAudio = s.Settings.Format != RecordingFormat::PNGSequence && s.AudioFrames > 0;
            if (s.AudioFrames == 0 && s.Settings.Format != RecordingFormat::PNGSequence)
            {
                std::error_code ec;
                std::filesystem::remove(s.AudioPath, ec);
            }
        }

        s.Saving.fetch_add(1);
        // Finishing the video file in the background: writing the remaining frames to the encoder, closing ffmpeg and adding the audio
        // could take hundreds of milliseconds; the editor used to freeze meanwhile (~0.2 s when pressing Record to finish a recording).
        // 384: everything the finishing needs is the stopped recording's own (its session, paths and counts), so a new recording can
        // start at once
        auto done = std::make_shared<std::atomic<bool>>(false);
        std::thread finalizer([&s, session, done, muxAudio, audioPath, format = s.Settings.Format, output = s.Output, frames = s.Frames,
                               elapsed = s.Elapsed, ffmpegExe = s.FFmpegExe] {
            auto SetText = [&s](std::string& field, const std::string& value) { std::lock_guard<std::mutex> lock(s.TextMutex); field = value; };
            std::string error;
            if (session)
            {
                if (session->Worker.joinable())
                    session->Worker.join();
                {
                    std::lock_guard<std::mutex> lock(session->Mutex);
                    error = session->Error;
                }
                if (session->FFmpeg)
                {
                    // ffmpeg finishes the file when stdin closes; wait briefly
                    session->FFmpeg->CloseInput();
                    for (int i = 0; i < 1000 && session->FFmpeg->IsRunning(); ++i)
                    {
                        std::string out = session->FFmpeg->ReadAvailable();
                        if (!out.empty())
                            CQ_CORE_WARN("[Recorder] ffmpeg: {0}", out);
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    }
                    if (session->FFmpeg->IsRunning())
                        session->FFmpeg->Terminate();
                    else if (session->FFmpeg->GetExitCode() != 0 && error.empty())
                        error = "ffmpeg exited with code " + std::to_string(session->FFmpeg->GetExitCode());
                    session->FFmpeg.reset();
                }
            }
            if (!error.empty())
                SetText(s.LastError, error);
            // 364: if no frame came (the recorded view was not drawn), no unplayable empty video (only a header) and no audio file are
            // left
            if (frames == 0)
            {
                std::error_code ec;
                if (!audioPath.empty())
                    std::filesystem::remove(audioPath, ec);
                std::filesystem::remove(output, ec);   // an empty folder for a PNG sequence
                const std::string msg = "Nothing was recorded (the recorded view was not drawn), so no file was saved.";
                SetText(s.LastError, msg);
                SetText(s.LastOutput, std::string());
                CQ_CORE_WARN("[Recorder] {0}", msg);
                s.Saving.fetch_sub(1);
                done->store(true);
                return;
            }
            // Audio + image in a single file (the image is not re-encoded)
            if (muxAudio && error.empty())
            {
                namespace fs = std::filesystem;
                const fs::path video(output);
                const fs::path tmp = video.parent_path() / (video.stem().string() + ".mux" + video.extension().string());
                const std::string audioCodec = format == RecordingFormat::WebM ? "-c:a libopus -b:a 160k" : "-c:a aac -b:a 192k";
                const std::string cmd = Quote(ffmpegExe) + " -y -hide_banner -loglevel error -i " + Quote(output) + " -i " + Quote(audioPath)
                    + " -map 0:v:0 -map 1:a:0 -c:v copy " + audioCodec + " -shortest " + Quote(tmp.string());
                ProcessRunner mux;
                bool ok = false;
                if (mux.Start(cmd, video.parent_path()))
                {
                    for (int i = 0; i < 6000 && mux.IsRunning(); ++i)
                    {
                        std::string out = mux.ReadAvailable();
                        if (!out.empty())
                            CQ_CORE_WARN("[Recorder] ffmpeg (audio): {0}", out);
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    }
                    ok = !mux.IsRunning() && mux.GetExitCode() == 0;
                }
                std::error_code ec;
                if (ok && fs::exists(tmp, ec) && fs::file_size(tmp, ec) > 0)
                {
                    fs::rename(tmp, video, ec);
                    fs::remove(audioPath, ec);
                }
                else
                {
                    fs::remove(tmp, ec);
                    SetText(s.LastError, "could not add the sound to the video (kept next to it: " + fs::path(audioPath).filename().string() + ")");
                }
            }
            SetText(s.LastOutput, output);
            CQ_CORE_INFO("[Recorder] Saved {0} frames ({1:.1f}s) to {2}", frames, elapsed, output);
            s.Saving.fetch_sub(1);
            done->store(true);
        });
        std::lock_guard<std::mutex> lock(s.FinalizerMutex);
        s.Finalizers.push_back({ std::move(finalizer), done });
    }

    void Recorder::SubmitFrame(uint32_t textureID, uint32_t width, uint32_t height, float deltaSeconds)
    {
        auto& s = S();
        if (!s.Recording || textureID == 0 || !s.Cur)
            return;
        if (width != s.SourceWidth || height != s.SourceHeight)
        {
            // The view size changed: finish the recording safely
            CQ_CORE_WARN("[Recorder] view resized during recording, stopping");
            Stop();
            return;
        }

        const float frameTime = 1.0f / (float)s.Settings.FrameRate;
        // With a fixed step every frame is exactly one video frame (no duplication / skipping)
        if (s.Fixed)
            deltaSeconds = frameTime;
        s.Elapsed += deltaSeconds;
        s.Accumulator += deltaSeconds;
        if (s.Fixed)
            s.Accumulator = frameTime;
        if (s.Accumulator < frameTime)
            return;

        // Read the texture once; copy it if needed to keep the frame rate
        size_t bytes = (size_t)s.SourceWidth * s.SourceHeight * 4;
        s.Scratch.resize(bytes);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTextureImage(textureID, 0, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)bytes, s.Scratch.data());

        // Crop (even size) + make the alpha opaque
        std::vector<uint8_t> pixels((size_t)s.Width * s.Height * 4);
        for (uint32_t y = 0; y < s.Height; ++y)
            memcpy(&pixels[(size_t)y * s.Width * 4], &s.Scratch[(size_t)y * s.SourceWidth * 4], (size_t)s.Width * 4);
        for (size_t i = 3; i < pixels.size(); i += 4)
            pixels[i] = 255;

        int copies = 0;
        while (s.Accumulator >= frameTime && copies < 4)
        {
            s.Accumulator -= frameTime;
            ++copies;
        }
        if (s.Accumulator > frameTime) // far behind: drop the accumulated time
            s.Accumulator = 0.0f;

        Session& ss = *s.Cur;
        // 384: the queue holds up to 256 MB of frames (at least 12): ffmpeg reads nothing until it has started (loaded its libraries and
        // the encoder), which takes 0.5 s or more the first time after a boot (a cold disk). With a 12-frame limit the main thread then
        // waited for the encoder and the editor froze when Record was pressed (315 ms with an ffmpeg that starts 0.6 s late; now no wait).
        // If the encoder really cannot keep up the queue still fills and the game waits (memory does not blow up)
        const size_t frameBytes = std::max<size_t>((size_t)ss.Width * ss.Height * 4, 1);
        const size_t queueLimit = std::max<size_t>(12, (size_t(256) << 20) / frameBytes);
        for (int c = 0; c < copies; ++c)
        {
            std::unique_lock<std::mutex> lock(ss.Mutex);
            ss.Cv.wait(lock, [&] { return ss.Queue.size() < queueLimit; });
            Frame f;
            f.Index = s.Frames++;
            f.Pixels = (c + 1 == copies) ? std::move(pixels) : pixels;
            ss.Queue.push_back(std::move(f));
            lock.unlock();
            ss.Cv.notify_all();
        }

        DrainAudio();
        if (s.Settings.MaxDuration > 0.0f && s.Elapsed >= s.Settings.MaxDuration)
            Stop();
    }
}
