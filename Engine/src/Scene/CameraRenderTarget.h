#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

// Camera -> texture (Godot SubViewport + ViewportTexture / Unity Camera.targetTexture): a camera with this component
// draws not to the screen but to the "rt://Name" texture; the texture can be used in any texture field (security
// camera, minimap, mirror, portal). The scene is drawn in HDR and resolved into an sRGB texture with ACES tone mapping
// + exposure. Updated once per frame per scene.
namespace Conqueror
{
    class Scene;

    enum class RenderTargetUpdate : int { Always = 0, Once, Disabled };

    struct RenderTargetComponent
    {
        std::string Asset;                    // .cqrt Render Texture (if set, the name and size come from it)
        std::string Name = "CameraView";
        int Width = 512;
        int Height = 512;
        RenderTargetUpdate UpdateMode = RenderTargetUpdate::Always;
        float Exposure = 0.0f;                // EV (added to the scene's exposure)
        // 313: Unity RenderTexture.antiAliasing / useMipMap + autoGenerateMips. Anti-aliasing: 0 none, 1 2x, 2 4x, 3 8x MSAA (the
        // scene is drawn into a multisampled target, then resolved); mipmaps: generated after every draw, so a minified texture (a
        // small preview, a distant monitor) does not look stepped / grainy
        int AntiAliasing = 0;
        bool GenerateMipmaps = false;

        // Runtime
        bool RenderedOnce = false;
        int Renders = 0;                      // bilgi
    };

    namespace CameraRenderTargets
    {
        // Called before the main view (once per frame per scene)
        CQ_API void Render(Scene& scene);
        // GPU resources (before the Renderer shuts down)
        CQ_API void Shutdown();
    }

    void RegisterRenderTargetComponents();
}
