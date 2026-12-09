#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>

// The counterpart of Unity's VideoPlayer. Sources:
//  - Motion-JPEG AVI (.avi; JPEG frames, PCM 16-bit audio) - a dependency-free decoder
//  - Animated GIF (.gif), an image sequence (a folder full of PNG / JPG files)
//  - Others (.mp4, .webm, .mov, .mkv): converted once to MJPEG AVI and cached if the system has ffmpeg
// Output: a mesh texture (TV screen), Raw Image (UI), Sprite Renderer, the camera's far / near plane, or the script only.
namespace Conqueror
{
    class Scene;
    class Texture2D;
    struct RenderCamera;

    enum class VideoRenderMode : int { MaterialOverride = 0, CameraFarPlane, CameraNearPlane, RawImage, SpriteRenderer, APIOnly };
    enum class VideoAudioOutput : int { None = 0, Direct };

    struct VideoPlayerComponent
    {
        std::string Source;
        bool PlayOnAwake = true;
        bool Loop = true;
        float PlaybackSpeed = 1.0f;
        VideoRenderMode RenderMode = VideoRenderMode::MaterialOverride;
        uint64_t Target = 0;                    // target entity (0 = itself)
        bool Emissive = true;                   // Material Override: glow like a screen
        float CameraAlpha = 1.0f;               // transparency on the camera planes
        VideoAudioOutput AudioOutput = VideoAudioOutput::Direct;
        float Volume = 1.0f;
        float ImageSequenceFrameRate = 24.0f;   // image sequence frame rate

        // Runtime (info)
        bool IsPlaying = false;
        float Time = 0.0f;
        float Length = 0.0f;
        int Frame = -1;
        int FrameCount = 0;
        int Width = 0, Height = 0;
        float FrameRate = 0.0f;
        std::string Status;
    };

    namespace VideoPlayers
    {
        CQ_API void Update(Scene& scene, float dt);
        // Camera plane modes (game view): far = after the sky, near = on top of everything
        CQ_API void RenderCameraPlanes(Scene& scene, bool farPlane);
        CQ_API void Release(Scene* scene);
        CQ_API void Play(Scene& scene, uint32_t entity);
        CQ_API void Pause(Scene& scene, uint32_t entity);
        CQ_API void Stop(Scene& scene, uint32_t entity);
        CQ_API void Seek(Scene& scene, uint32_t entity, float seconds);
        CQ_API std::shared_ptr<Texture2D> GetTexture(Scene& scene, uint32_t entity);
        CQ_API void Shutdown();
    }

    void RegisterVideoComponents();
}
