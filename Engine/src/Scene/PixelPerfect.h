#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>

// Unity 2D Pixel Perfect Camera: pixel art is shown at integer multiples, without jitter.
//  - Camera size: one texture pixel = an integer (zoom) number of screen pixels
//  - Upscale Render Texture: the scene is drawn at a low resolution close to the reference resolution and scaled up with nearest neighbour
//  - Crop Frame X/Y: a black frame outside the reference resolution (letterbox / pillarbox)
//  - Pixel Snapping: sprite and camera positions are snapped to the pixel grid
namespace Conqueror
{
    class Scene;
    class Entity;

    struct PixelPerfectCameraComponent
    {
        int AssetsPPU = 100;
        glm::vec2 ReferenceResolution{ 320.0f, 180.0f };
        bool UpscaleRenderTexture = false;
        bool PixelSnapping = false;
        bool CropFrameX = false;
        bool CropFrameY = false;
        bool StretchFill = false;          // fill the screen when both axes are cropped (a non-integer scale)
        // Runtime
        int CurrentZoom = 1;
    };

    namespace PixelPerfect
    {
        struct View
        {
            bool Active = false;
            uint32_t RenderWidth = 0, RenderHeight = 0;   // the resolution the scene is drawn at
            glm::ivec4 Output{ 0 };                       // the rectangle the final image goes into (x, y, w, h)
            bool PointSample = false;
            int Zoom = 1;
        };

        // If the primary camera has a Pixel Perfect Camera, computes the resolutions and sets the camera's
        // size
        CQ_API View Resolve(Scene& scene, uint32_t screenWidth, uint32_t screenHeight);
        // Sprite / camera position grid (pixels per world unit; 0 = off)
        CQ_API float SnapGrid(Scene& scene, Entity camera);
    }

    void RegisterPixelPerfectComponents();
}
