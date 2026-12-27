// This file is part of the FidelityFX SDK.
//
// Copyright (c) 2022-2023 Advanced Micro Devices, Inc. All rights reserved.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.

#define GROUP_SIZE  8

#define FSR_RCAS_DENOISE 1

void WriteUpscaledOutput(FFX_MIN16_U2 iPxHrPos, FfxFloat32x3 fUpscaledColor)
{
    StoreUpscaledOutput(FFX_MIN16_I2(iPxHrPos), fUpscaledColor);
}

#define FSR_RCAS_F
FfxFloat32x4 FsrRcasLoadF(FfxInt32x2 p)
{
    FfxFloat32x4 fColor = LoadRCAS_Input(p);

    fColor.rgb = PrepareRgb(fColor.rgb, Exposure(), PreExposure());

    return fColor;
}

void FsrRcasInputF(inout FfxFloat32 r, inout FfxFloat32 g, inout FfxFloat32 b) {}

#include "ffx_fsr1.h"


#if defined(FFX_GLSL)
// Conqueror Engine change (366): a pixel whose 3x3 output neighbourhood is all sky is not sharpened, as the engine already does after
// TAA, TAAU and native FSR AA (Sharpen.cqsh). The clouds have no texture detail to recover, and RCAS amplified FSR 2's slight
// column-to-column ripple when upscaling, so strafing past the pyramid left a vertical comb / checker pattern in the sky it uncovered
// (FSR AA + NIS). Sky is told by the engine's scene depth (r_cq_sky_depth, ffx_fsr2_common.h); unbound, every pixel is sharpened

FfxBoolean CqSkyOnly(FfxInt32x2 iPxPos)
{
    const FfxFloat32x2 fScale = FfxFloat32x2(RenderSize()) / FfxFloat32x2(DisplaySize());
    for (FfxInt32 k = 0; k < 9; ++k)
    {
        const FfxInt32x2 iOut = iPxPos + FfxInt32x2(k % 3 - 1, k / 3 - 1);
        if (!CqIsSky(FfxInt32x2((FfxFloat32x2(iOut) + 0.5f) * fScale)))
            return false;
    }
    return true;
}
#endif

#if defined(FFX_GLSL)
// Conqueror Engine change (Liste 3 item 8): while the camera moves FSR 2 resamples its history every frame; inside surfaces (texture and tile
// lines) the high frequency fell to 0.914 of the still image (FSR AA + NIS walking toward the FPS template's north-east corner) while
// silhouettes against the sky rose to 1.19 (their stair steps show more). The engine raises the sharpness inside surfaces more than at
// silhouettes: a pixel whose 5x5 output neighbourhood has the sky or a depth step (distance ratio over 5 %) keeps the dispatch's sharpness,
// the rest uses cbCq.fCqRcas.x (the same lobe scale encoding as RCASConfig().x). The same layout as ffx_fsr2_accumulate.h
layout (set = 1, binding = 60, std140) uniform cbCq_t
{
    FfxInt32 iCqLightingFreeze;
    FfxInt32 iCqCameraMoving;
    FfxInt32 iCqFogDelta;
    FfxInt32 iCqMagnify;
    mat4 mCqInvViewProj;
    mat4 mCqPrevViewProj;
    FfxFloat32x4 fCqProjScale;
    FfxFloat32x4 fCqRcas;
} cbCq;

FfxBoolean CqRcasEdge(FfxInt32x2 iPxPos)
{
    const FfxFloat32x2 fScale = FfxFloat32x2(RenderSize()) / FfxFloat32x2(DisplaySize());
    FfxFloat32 fNear = 1e30f, fFar = 0.0f;
    for (FfxInt32 k = 0; k < 25; ++k)
    {
        const FfxInt32x2 iOut = iPxPos + FfxInt32x2(k % 5 - 2, k / 5 - 2);
        const FfxInt32x2 iRender = clamp(FfxInt32x2((FfxFloat32x2(iOut) + 0.5f) * fScale), FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1));
        const FfxFloat32 fDepth = CQ_SCENE_DEPTH(texelFetch(r_cq_sky_depth, iRender, 0).r);
        if (fDepth >= 1.0f)
            return true;
        const FfxFloat32 fDistance = cbCq.fCqProjScale.w / (fDepth * 2.0f - 1.0f + cbCq.fCqProjScale.z);
        fNear = min(fNear, fDistance);
        fFar = max(fFar, fDistance);
    }
    return fFar > fNear * 1.05f + 0.02f;
}
#endif

// Conqueror Engine change (Liste 1 item 3): a depth silhouette in the 3x3 render pixels around the output pixel (the engine's scene depth,
// view-space distances apart by more than 5 %, or the sky next to geometry)
FfxBoolean CqGeometricEdge(FfxInt32x2 iPxPos)
{
    if (all(FFX_EQUAL(CqRCASConfigEdge(), RCASConfig())))
        return false;
    const FfxFloat32x2 fScale = FfxFloat32x2(RenderSize()) / FfxFloat32x2(DisplaySize());
    const FfxInt32x2 iCenter = FfxInt32x2((FfxFloat32x2(iPxPos) + 0.5f) * fScale);
    FfxFloat32 fNear = 1e30f, fFar = 0.0f;
    for (FfxInt32 k = 0; k < 9; ++k)
    {
        const FfxInt32x2 iSrc = clamp(iCenter + FfxInt32x2(k % 3 - 1, k / 3 - 1), FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1));
        const FfxFloat32 fDepth = CQ_SCENE_DEPTH(texelFetch(r_cq_sky_depth, iSrc, 0).r);
        const FfxFloat32 fView = fDepth >= 1.0f ? 1e30f : abs(GetViewSpaceDepth(fDepth));
        fNear = min(fNear, fView);
        fFar = max(fFar, fView);
    }
    return fFar > fNear * 1.05f + 0.05f;
}

void CurrFilter(FFX_MIN16_U2 pos)
{
    FfxUInt32x4 uRcasConfig = RCASConfig();
#if defined(FFX_GLSL)
    if (CqSkyOnly(FfxInt32x2(pos)))
    {
        WriteUpscaledOutput(pos, UnprepareRgb(PrepareRgb(LoadRCAS_Input(FfxInt32x2(pos)).rgb, Exposure(), PreExposure()), Exposure()));
        return;
    }
    FfxBoolean bInterior = false;
    if (cbCq.fCqRcas.x > 0.0f && !CqRcasEdge(FfxInt32x2(pos)))
    {
        uRcasConfig.x = ffxAsUInt32(cbCq.fCqRcas.x);
        bInterior = true;
    }
#endif
    FfxFloat32x3 c;
#if defined(FFX_GLSL)
    // Conqueror Engine changes: inside surfaces the stronger interior sharpness (Liste 3 item 8, uRcasConfig above); on a geometric edge the
    // sharpness without the engine's motion part (Liste 1 item 3: FSR 2 resamples its history while the camera moves and RCAS sharpens more then;
    // sharpened on the edges too, the wall top against the sky showed the render resolution's steps more while walking, fsr_wall_top_steps 53 pixels
    // per frame before the motion sharpening, 62-63 with it). The pixels between keep the dispatch's sharpness; the same whenever the camera is
    // still (both configs equal)
    FsrRcasF(c.r, c.g, c.b, pos, (!bInterior && CqGeometricEdge(FfxInt32x2(pos))) ? CqRCASConfigEdge() : uRcasConfig);
#else
    FsrRcasF(c.r, c.g, c.b, pos, uRcasConfig);
#endif

    c = UnprepareRgb(c, Exposure());

    WriteUpscaledOutput(pos, c);
}

void RCAS(FfxUInt32x3 LocalThreadId, FfxUInt32x3 WorkGroupId, FfxUInt32x3 Dtid)
{
    // Do remapping of local xy in workgroup for a more PS-like swizzle pattern.
    FfxUInt32x2 gxy = ffxRemapForQuad(LocalThreadId.x) + FfxUInt32x2(WorkGroupId.x << 4u, WorkGroupId.y << 4u);
    CurrFilter(FFX_MIN16_U2(gxy));
    gxy.x += 8u;
    CurrFilter(FFX_MIN16_U2(gxy));
    gxy.y += 8u;
    CurrFilter(FFX_MIN16_U2(gxy));
    gxy.x -= 8u;
    CurrFilter(FFX_MIN16_U2(gxy));
}
