#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "../../../../External/FidelityFX-FSR2/src/ffx-fsr2-api/ffx_fsr2.h"

// OpenGL 4.5 back end for AMD FidelityFX Super Resolution 2 (the SDK's FfxFsr2Interface). The resources are GL textures; the
// passes are compute programs compiled at run time from FSR 2's Vulkan GLSL sources with glslang (-> SPIR-V) and SPIRV-Cross
// (-> GLSL 450, combined samplers). The binding points are read from the program reflection.
namespace Conqueror::FSR2GL
{
    size_t GetScratchMemorySize();

    // shaderDirectory: the folder of the FSR 2 GLSL sources
    // (Engine/src/Shaders/Include/ThirdParty/FSR2)
    FfxErrorCode GetInterface(FfxFsr2Interface* outInterface, void* scratchBuffer, size_t scratchBufferSize, const std::string& shaderDirectory);

    // Registers a GL texture as an FSR 2 input / output resource (glInternalFormat: the texture's
    // internal format)
    FfxResource GetTextureResource(uint32_t texture, uint32_t width, uint32_t height, uint32_t glInternalFormat, const wchar_t* name,
                                   bool isDepth = false);

    // 354: on the following dispatches the accumulation pass freezes the history for a short light change (freeze); mask: an R8
    // texture at the internal resolution, a pixel > 0.5 (an object moving with its own velocity) does not freeze. Turned off with
    // false after the dispatch. 397: particles: the still pixels under the reactive mask's particles are frozen too
    void SetLightingFreeze(bool freeze, uint32_t mask, bool particles = false);

    // 366: the scene depth (internal resolution, sky 1.0). RCAS does not sharpen a pixel whose 3x3 output neighbourhood is
    // entirely sky; while the camera moves (cameraMoving) the accumulation pass takes this frame's sample of a pixel whose source
    // footprint is entirely sky with a wide Gaussian filter and the same weight in every column. Turned off with (0, false) after
    // the dispatch
    void SetSkyDepth(uint32_t depth, bool cameraMoving);

    // 367: the display-space change of this frame's input from the previous camera's distance fog (internal resolution, RGBA16F;
    // Composite.cqsh). The accumulate pass adds it to the reprojected history; 0 = none. Turned off with 0 after the dispatch
    void SetFogDelta(uint32_t texture);

    // The accumulated image of the last dispatch (output resolution, the input's colours, alpha: the pass's state), 0: none.
    // scratchBuffer: the one given to GetInterface, its context exists
    uint32_t GetHistoryTexture(const void* scratchBuffer);
    // 369: the camera moved this frame: this frame's jittered inverse view-projection, the previous frame's view-projection (column
    // major, 16 floats each) and this frame's focal length over the previous one; the accumulation pass lowers the history's share
    // where the image is magnified. nullptr: off
    void SetMagnify(const float* invViewProj, const float* prevViewProj, float projScale);
    // 399: the exact depth at display resolution (ExactDepth: range RG near / far view distance, share R, wide RG over 5 x 5) and the
    // projection's (2,2) / (3,2) elements; the accumulation pass rebuilds this frame's colour at depth edges from it. range 0: off
    void SetExactEdge(uint32_t range, uint32_t share, uint32_t wide, float projZx, float projZy);
    // Liste 3 item 8: RCAS's sharpness (0..1, the same scale as the dispatch's sharpness) for the pixels inside surfaces: while the camera
    // moves FSR 2 resamples its history every frame and the detail inside surfaces (texture and tile lines) loses ~9 % of its high
    // frequency, while silhouettes against the sky / a farther surface do not (they rather show their stair steps more). Pixels with the sky
    // or a depth step in their 3x3 keep the dispatch's sharpness. 0: off (every pixel the dispatch's sharpness). Turned off with 0 after the
    // dispatch
    void SetRcasInterior(float sharpness);
}
