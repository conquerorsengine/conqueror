#pragma once

#include "Core/Base/Base.h"
#include "Core/Project/ProjectSettings.h"

#include <cstdint>

namespace Conqueror
{
    class Scene;
    class Texture2D;
    struct RenderCamera;

    // Unity Quality Settings > Texture Streaming (Mipmap Streaming): the settings are in
    // ProjectSettings::Quality().Streaming. Textures with "Streaming Mipmaps" on at import are uploaded to the GPU only
    // down to the mip level the cameras need: a distant object's texture stays small, and when you get closer the detailed
    // level is decoded and uploaded in the background. If the total texture memory exceeds the budget, the low-priority
    // textures shrink first

    // Unity Streaming Controller: added to a camera. With Add All Cameras off, only the textures these cameras see
    // are loaded. Mip Bias > 0 a coarser level (saves memory), < 0 more detailed. Preload: load the textures before
    // the camera draws (e.g. before a camera cut) (StreamingSetPreloading)
    struct StreamingControllerComponent
    {
        float StreamingMipBias = 0.0f;
        float PreloadTimeLeft = 0.0f;   // runtime (seconds)
    };

    namespace TextureStreaming
    {
        struct Stats
        {
            bool Enabled = false;
            int StreamingTextures = 0;
            int PendingLoads = 0;
            float StreamingMB = 0.0f;   // the current memory of the streamed textures
            float DesiredMB = 0.0f;     // the memory at the requested levels
            float TotalMB = 0.0f;       // all textures
            float BudgetMB = 0.0f;
        };

        CQ_API const TextureStreamingSettings& Settings();
        // The starting level of a newly loaded streamed texture (0 = full if streaming is off)
        CQ_API int InitialLevel(uint32_t width, uint32_t height);
        CQ_API void Register(Texture2D* texture);
        CQ_API void Unregister(Texture2D* texture);
        // The levels a view (camera) needs: from the distance of the Mesh Renderers in the scene, the mesh UV density,
        // the material Tiling and the screen height
        CQ_API void RequestView(Scene& scene, const RenderCamera& camera, float mipBias);
        // The Streaming Controller cameras whose Preloading time is running (while the game view is
        // drawn)
        CQ_API void RequestPreloads(Scene& scene, uint32_t width, uint32_t height);
        // Once per frame (at the start of the frame): uploads the finished decodes, applies the
        // requested levels with the budget
        CQ_API void Tick();
        CQ_API Stats GetStats();
        CQ_API int PendingCount();
    }

    void RegisterTextureStreamingComponents();
}
