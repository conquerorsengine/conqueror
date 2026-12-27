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

#ifndef FFX_FSR2_ACCUMULATE_H
#define FFX_FSR2_ACCUMULATE_H

// Conqueror Engine change (354): a short lighting change that the renderer reports (a muzzle flash light, at most 6 frames) is not
// written into the history, as in the engine's TAA and TAAU (338): at a 1:1 ratio with a still camera the history weight is high and
// thin details are only clipped by the variance box, so the flash frame stayed in the tile lines of a ceiling and faded over ~1.5 s.
// In those frames an existing, still, non-disoccluded, non-reactive pixel that is not on an object moving on its own (r_cq_freeze_mask)
// keeps its reprojected history, lock and luma history unchanged, while the output shows the frame exactly as before (the flash
// included). Showing the frozen history plus the light's low-frequency contribution instead left outlines where frozen and normal
// pixels met (smoke puffs, the flame's quad, the weapon's vacated area)
#if defined(FFX_GLSL)
layout (set = 1, binding = 60, std140) uniform cbCq_t
{
    FfxInt32 iCqLightingFreeze; // bit 1: a short light change (354); bit 2: particles drawn into the reactive mask this frame (397)
    FfxInt32 iCqCameraMoving;   // 366: the camera moved this frame (CqSkyUpsample)
    FfxInt32 iCqFogDelta;       // 367: r_cq_fog_delta is bound (the camera moved and the scene has distance fog)
    FfxInt32 iCqMagnify;        // 369: the camera moved; mCqInvViewProj / mCqPrevViewProj / fCqProjScale are set
    mat4 mCqInvViewProj;        // 369: this frame's (jittered) inverse view-projection
    mat4 mCqPrevViewProj;       // 369: the previous frame's view-projection
    FfxFloat32x4 fCqProjScale;  // 369: x = this frame's focal length / the previous frame's (zoom by field of view); 399: y = 1: the
                                // exact depth is bound (r_cq_exact_*), z / w = the projection's (2,2) / (3,2) (distance = w / (z_ndc + z))
    FfxFloat32x4 fCqRcas;       // Liste 3 item 8: x = RCAS's lobe scale inside surfaces (0: off), used by the RCAS pass (ffx_fsr2_rcas.h)
} cbCq;
// Conqueror Engine change (367): distance fog grows with the camera's distance and the history carries the previous camera's fog
// amount; flying back, the pyramid's faces lagged ~2 levels darker and brightened after stopping. The engine's composite writes the
// display-space change of each input pixel from the previous camera's fog (render resolution), added to the reprojected history
layout (set = 1, binding = 63) uniform texture2D r_cq_fog_delta;
FfxFloat32x3 CqFogDelta(FfxInt32x2 iPxHrPos)
{
    if (cbCq.iCqFogDelta == 0)
        return FfxFloat32x3(0.0f, 0.0f, 0.0f);
    const FfxInt32x2 iSrc = FfxInt32x2(floor((FfxFloat32x2(iPxHrPos) + 0.5f) * DownscaleFactor()));
    return texelFetch(r_cq_fog_delta, clamp(iSrc, FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1)), 0).rgb;
}
// Conqueror Engine change (369): how much the image grew at this pixel in this frame (the surface point's previous view distance over its
// current one, times the focal length ratio; 0 when it shrank, on the sky and with a still camera), as native TAA and TAAU compute it
#ifndef CQ_MAGNIFY_K
#define CQ_MAGNIFY_K 0.05f
#endif
FfxFloat32 CqMagnify(FfxInt32x2 iPxHrPos)
{
    if (cbCq.iCqMagnify == 0)
        return 0.0f;
    const FfxInt32x2 iSrc = clamp(FfxInt32x2(floor((FfxFloat32x2(iPxHrPos) + 0.5f) * DownscaleFactor())), FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1));
    const FfxFloat32 fDepth = CQ_SCENE_DEPTH(texelFetch(r_cq_sky_depth, iSrc, 0).r);
    if (fDepth >= 1.0f)
        return 0.0f;
    const FfxFloat32x2 fNdc = (FfxFloat32x2(iSrc) + 0.5f) / FfxFloat32x2(RenderSize()) * 2.0f - 1.0f;
    FfxFloat32x4 fWorld = cbCq.mCqInvViewProj * FfxFloat32x4(fNdc, fDepth * 2.0f - 1.0f, 1.0f);
    if (abs(fWorld.w) < 1e-8f)
        return 0.0f;
    const FfxFloat32 fNowW = 1.0f / abs(fWorld.w);
    fWorld /= fWorld.w;
    const FfxFloat32 fPrevW = (cbCq.mCqPrevViewProj * fWorld).w;
    if (fPrevW <= 0.0f)
        return 0.0f;
    return ffxMax(fPrevW / ffxMax(fNowW, 1e-4f) * cbCq.fCqProjScale.x - 1.0f, 0.0f);
}

layout (set = 1, binding = 61) uniform texture2D r_cq_freeze_mask;

// How much of the pixel is frozen (0..1), smooth in the reactive and depth clip factors and in the motion. A sprite of this frame
// (flame, smoke) takes the normal path: frozen under it, the display had to show the raw sprite pixels and its outline (with the
// ceiling's lines aliased inside it) stayed visible for a few frames. A moving pixel (the camera kicked by recoil) is not frozen: its
// history would only be resampled for those frames, softening the floor's lines afterwards; with motion the history weight is low
// and the flash fades quickly anyway
FfxFloat32 CqFreezeWeight(const AccumulationPassCommonParams params)
{
    if ((cbCq.iCqLightingFreeze & 1) == 0 || !params.bIsExistingSample || params.bIsResetFrame)
        return 0.0f;
    const FfxInt32x2 iRenderPos = FfxInt32x2(params.fHrUv * FfxFloat32x2(RenderSize()));
    if (texelFetch(r_cq_freeze_mask, iRenderPos, 0).r > 0.5f)
        return 0.0f;
    return (1.0f - smoothstep(0.02f, 0.3f, params.fDilatedReactiveFactor)) * (1.0f - smoothstep(0.02f, 0.3f, params.fDepthClipFactor))
         * (1.0f - smoothstep(0.02f, 0.1f, params.fHrVelocity));
}
FfxBoolean CqLightingFreezeFrame()
{
    return (cbCq.iCqLightingFreeze & 1) != 0;
}
// Conqueror Engine change (397): a still pixel under particles (smoke, sparks, dust: the reactive mask) keeps its reprojected history,
// lock and luma history unchanged as in a light change (354), and the output shows the frame as FSR 2 accumulates it (the smoke
// included). The reactive factor cut the history's weight there: the thin gaps between the cubes (kept by locks and a long accumulation)
// lost their darkness under the muzzle smoke and had not come back 40 frames after a shot (FSR AA + CAS 0.77 -> 0.63-0.67 of SSAA's,
// 0.72 at the end). Objects moving on their own (r_cq_freeze_mask) and moving pixels are not frozen
FfxFloat32 CqParticleFreezeWeight(const AccumulationPassCommonParams params)
{
    if ((cbCq.iCqLightingFreeze & 2) == 0 || !params.bIsExistingSample || params.bIsResetFrame)
        return 0.0f;
    const FfxInt32x2 iRenderPos = FfxInt32x2(params.fHrUv * FfxFloat32x2(RenderSize()));
    if (texelFetch(r_cq_freeze_mask, iRenderPos, 0).r > 0.5f)
        return 0.0f;
    return smoothstep(0.003f, 0.01f, params.fDilatedReactiveFactor) * (1.0f - smoothstep(0.02f, 0.3f, params.fDepthClipFactor))
         * (1.0f - smoothstep(0.1f, 0.25f, params.fHrVelocity));
}

// Conqueror Engine change (366): while the camera moves, a pixel whose source footprint is all sky takes this frame's sample from a
// wide Gaussian (sigma 0.9 output pixels) and with the same weight in every column, as TAAU does since 366. The 2-lobe Lanczos of the
// few jittered samples that a newly uncovered pixel has, and a weight tied to how close the nearest sample falls, settled neighbouring
// columns differently: strafing past the pyramid left a vertical comb / checker pattern in the sky it uncovered (FSR AA, and through the
// upscale FSR AA + NIS). Clouds have no texture detail that the narrow kernel would keep; edges and geometry keep the SDK path, and a
// still camera keeps it everywhere (the clouds' sharpness does not change when the camera stops)
FfxBoolean CqSkyMovingPixel(const AccumulationPassCommonParams params)
{
    if (cbCq.iCqCameraMoving == 0)
        return FFX_FALSE;
    const FfxInt32x2 iSrc = FfxInt32x2(floor((FfxFloat32x2(params.iPxHrPos) + 0.5f) * DownscaleFactor()));
    for (FfxInt32 k = 0; k < 16; ++k)
        if (!CqIsSky(iSrc + FfxInt32x2(k % 4 - 1, k / 4 - 1)))
            return FFX_FALSE;
    return FFX_TRUE;
}

FfxFloat32x4 CqSkyUpsample(const AccumulationPassCommonParams params)
{
    const FfxFloat32x2 fSrcOutputPos = (FfxFloat32x2(params.iPxHrPos) + 0.5f) * DownscaleFactor();
    const FfxInt32x2 iSrc = FfxInt32x2(floor(fSrcOutputPos));
    const FfxFloat32 fSigma = 0.9f * DownscaleFactor().x;   // source pixels
    const FfxFloat32 fInvTwoSigmaSq = 0.5f / (fSigma * fSigma);
    FfxFloat32x4 fColorAndWeight = FfxFloat32x4(0.0f, 0.0f, 0.0f, 0.0f);
    for (FfxInt32 k = 0; k < 16; ++k)
    {
        const FfxInt32x2 iPos = iSrc + FfxInt32x2(k % 4 - 1, k / 4 - 1);
        const FfxFloat32x2 fOffset = (FfxFloat32x2(iPos) + 0.5f - Jitter()) - fSrcOutputPos;
        const FfxFloat32 fWeight = exp(-dot(fOffset, fOffset) * fInvTwoSigmaSq);
        const FfxInt32x2 iLoad = clamp(iPos, FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1));
        fColorAndWeight += FfxFloat32x4(LoadPreparedInputColor(iLoad) * fWeight, fWeight);
    }
    return FfxFloat32x4(fColorAndWeight.xyz / ffxMax(fColorAndWeight.w, FSR2_EPSILON), fAverageLanczosWeightPerFrame);
}

// Conqueror Engine change (399): edges from the exact depth, as TAAU does (334 / 352). The engine renders the opaque draws again without
// jitter at 4 x 4 samples per display pixel (ExactDepth): per display pixel the nearest / farthest view distance and the near surface's
// share of the pixel. FSR 2 reconstructs this frame's colour with a Lanczos over the jittered render pixels around the display pixel;
// at a silhouette that kernel mixes both surfaces by where the render grid happens to fall (at 67 % a 3-pixel pattern), and walking
// toward the north-east corner the wall's top edge against the sky came out in small steps (FSR AA + CAS: edge roughness 0.25 pixels,
// SSAA 0.14). Here, near a depth edge, the render pixels are sorted by their distance into the display pixel's near and far surface:
// a display pixel on one surface takes only that surface's samples, a two-surface pixel the two surfaces' colours by its exact share.
// The history of such a pixel is held to the same surfaces (CqExactEdgeHistory)
layout (set = 1, binding = 64) uniform texture2D r_cq_exact_range;   // RG: near / far view distance per display pixel (1e30: sky)
layout (set = 1, binding = 65) uniform texture2D r_cq_exact_share;   // R: share of the pixel's samples on the near surface
layout (set = 1, binding = 66) uniform texture2D r_cq_exact_wide;    // RG: near / far of the range over 5 x 5 display pixels

// FSR 2's prepared colour (YCoCg of the input times the exposure) <-> linear light of the sRGB-encoded display input
FfxFloat32x3 CqDecodeDisplay(FfxFloat32x3 fYCoCg)
{
    const FfxFloat32x3 c = ffxSaturate(UnprepareRgb(YCoCgToRGB(fYCoCg), Exposure()));
    return ffxLerp(c / 12.92f, pow((c + 0.055f) / 1.055f, FfxFloat32x3(2.4f, 2.4f, 2.4f)), FfxFloat32x3(greaterThan(c, FfxFloat32x3(0.04045f, 0.04045f, 0.04045f))));
}

FfxFloat32x3 CqEncodeDisplay(FfxFloat32x3 fLinear)
{
    const FfxFloat32x3 l = ffxSaturate(fLinear);
    const FfxFloat32x3 c = ffxLerp(l * 12.92f, 1.055f * pow(l, FfxFloat32x3(1.0f / 2.4f, 1.0f / 2.4f, 1.0f / 2.4f)) - 0.055f, FfxFloat32x3(greaterThan(l, FfxFloat32x3(0.0031308f, 0.0031308f, 0.0031308f))));
    return RGBToYCoCg(PrepareRgb(c, Exposure(), PreExposure()));
}

FfxFloat32 CqSourceDistance(FfxInt32x2 iPos)
{
    const FfxFloat32 fDepth = CQ_SCENE_DEPTH(texelFetch(r_cq_sky_depth, clamp(iPos, FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1)), 0).r);
    return fDepth >= 1.0f ? 1e30f : cbCq.fCqProjScale.w / (fDepth * 2.0f - 1.0f + cbCq.fCqProjScale.z);
}

// Returns 0 (no change), 1 (one surface: fNearOut, its samples' range in fLoOut / fHiOut) or 2 (two surfaces: fNearOut, fFarOut, fShareOut)
FfxInt32 CqExactEdge(const AccumulationPassCommonParams params, FfxFloat32 fReactiveFactor, FFX_PARAMETER_INOUT FfxFloat32x4 fColorAndWeight, FFX_PARAMETER_OUT FfxFloat32x3 fNearOut,
                     FFX_PARAMETER_OUT FfxFloat32x3 fFarOut, FFX_PARAMETER_OUT FfxFloat32 fShareOut, FFX_PARAMETER_OUT FfxFloat32x3 fLoOut,
                     FFX_PARAMETER_OUT FfxFloat32x3 fHiOut)
{
    fNearOut = FfxFloat32x3(0.0f, 0.0f, 0.0f);
    fFarOut = fNearOut;
    fShareOut = 1.0f;
    fLoOut = FfxFloat32x3(1e9f, 1e9f, 1e9f);
    fHiOut = FfxFloat32x3(-1e9f, -1e9f, -1e9f);
    if (cbCq.fCqProjScale.y < 0.5f)
        return 0;
    const FfxInt32x2 iPx = params.iPxHrPos;
    const FfxFloat32x2 fWide = texelFetch(r_cq_exact_wide, iPx, 0).rg;
    // One surface (or only sky) everywhere around: nothing to sort
    if (fWide.x > 1e29f || (fWide.y < 1e29f && fWide.y <= fWide.x * 1.02f + 0.02f))
        return 0;
    const FfxFloat32x2 fRange = texelFetch(r_cq_exact_range, iPx, 0).rg;
    const FfxBoolean bSky = fRange.x > 1e29f;
    const FfxBoolean bFarSky = fRange.y > 1e29f;
    const FfxBoolean bMixed = !bSky && (bFarSky || fRange.y > fRange.x * 1.02f + 0.02f);
    const FfxFloat32x2 fSrcOutputPos = (FfxFloat32x2(iPx) + 0.5f) * DownscaleFactor();
    const FfxInt32x2 iSrc = FfxInt32x2(floor(fSrcOutputPos));
    // The SDK's own Lanczos weights (ComputeUpsampledColorAndWeight), each surface's sum normalised on its own and kept inside the range
    // of its samples (deringing per surface)
    const FfxFloat32 fKernelReactiveFactor = ffxMax(fReactiveFactor, FfxFloat32(params.bIsNewSample));
    const FfxFloat32 fKernelBiasMax = ComputeMaxKernelWeight() * (1.0f - fKernelReactiveFactor);
    const FfxFloat32 fKernelBiasMin = ffxMax(1.0f, ((1.0f + fKernelBiasMax) * 0.3f));
    const FfxFloat32 fKernelBiasFactor = ffxMax(0.0f, ffxMax(0.25f * params.fDepthClipFactor, fKernelReactiveFactor));
    const FfxFloat32 fKernelBias = ffxLerp(fKernelBiasMax, fKernelBiasMin, fKernelBiasFactor);
    FfxFloat32x3 fFarLo = FfxFloat32x3(1e9f, 1e9f, 1e9f), fFarHi = FfxFloat32x3(-1e9f, -1e9f, -1e9f);
    FfxFloat32x3 fNear = FfxFloat32x3(0.0f, 0.0f, 0.0f), fFar = FfxFloat32x3(0.0f, 0.0f, 0.0f);
    FfxFloat32 fWNear = 0.0f, fWFar = 0.0f;
    FfxBoolean bOther = FFX_FALSE;
    for (FfxInt32 k = 0; k < 16; ++k)
    {
        const FfxInt32x2 iPos = iSrc + FfxInt32x2(k % 4 - 1, k / 4 - 1);
        const FfxFloat32x2 fOffset = (FfxFloat32x2(iPos) + 0.5f - Jitter()) - fSrcOutputPos;
        const FfxFloat32 fDist = CqSourceDistance(iPos);
        // A sample outside every surface the exact depth sees around the pixel is a draw it does not record (a particle, a billboard):
        // the SDK's colour stays
        if (fDist < fWide.x * 0.97f - 0.02f || (fWide.y < 1e29f && fDist > fWide.y * 1.03f + 0.02f))
            return 0;
        const FfxBoolean bNearOk = bSky ? (fDist > 1e29f) : (fDist < 1e29f && abs(fDist - fRange.x) < 0.03f * fRange.x + 0.02f);
        const FfxBoolean bFarOk = bMixed && (bFarSky ? (fDist > 1e29f) : (fDist < 1e29f && abs(fDist - fRange.y) < 0.03f * fRange.y + 0.02f));
        const FfxBoolean bInNear = bNearOk && !(bFarOk && abs(fDist - fRange.y) < abs(fDist - fRange.x));
        const FfxFloat32 fWeight = GetUpsampleLanczosWeight(fOffset, fKernelBias);
        const FfxInt32x2 iLoad = clamp(iPos, FfxInt32x2(0, 0), RenderSize() - FfxInt32x2(1, 1));
        if (bInNear) {
            const FfxFloat32x3 fColor = LoadPreparedInputColor(iLoad);
            fNear += fColor * fWeight;
            fWNear += fWeight;
            if (fWeight > 0.01f) {
                fLoOut = ffxMin(fLoOut, fColor);
                fHiOut = ffxMax(fHiOut, fColor);
            }
        } else if (bFarOk) {
            const FfxFloat32x3 fColor = LoadPreparedInputColor(iLoad);
            fFar += fColor * fWeight;
            fWFar += fWeight;
            if (fWeight > 0.01f) {
                fFarLo = ffxMin(fFarLo, fColor);
                fFarHi = ffxMax(fFarHi, fColor);
            }
        } else {
            bOther = bOther || fWeight > 0.01f;
        }
    }
    if (!bMixed) {
        // One surface in this pixel: its own samples only, when samples of another surface are near enough to weigh in
        if (!bOther || fWNear < 0.1f)
            return 0;
        fNearOut = clamp(fNear / fWNear, fLoOut, fHiOut);
        fColorAndWeight.xyz = fNearOut;
        return 1;
    }
    if (fWNear < 0.1f || fWFar < 0.1f)
        return 0;
    // The exact depth knows the nearest and the farthest surface of the pixel, the render samples near enough in distance to the
    // nearest are taken as its colour. When those samples differ widely, a third surface is in there (the wall's sunlit top and its dark
    // front seen from above against the sky: the exact share counts both as near, the samples mostly see the front), and the two-colour
    // mix would put the front's colour where the thin top is: the SDK's colour stays
    if (fHiOut.x - fLoOut.x > 0.25f * ffxMax(fHiOut.x, 0.02f) || fFarHi.x - fFarLo.x > 0.25f * ffxMax(fFarHi.x, 0.02f))
        return 0;
    const FfxFloat32 fShare = texelFetch(r_cq_exact_share, iPx, 0).r;
    fNearOut = clamp(fNear / fWNear, fLoOut, fHiOut);
    fFarOut = clamp(fFar / fWFar, fFarLo, fFarHi);
    // The share is of the pixel's area, so the two colours are mixed as light: FSR 2's input here is the 8-bit display image (sRGB),
    // and a mix of the encoded values put too little of the brighter surface into the edge row (the wall's top row against the sky
    // came out at 101 levels in a frame, mixed as light 115, a 4 x 4 box-filtered supersampling gives 121-124)
    const FfxFloat32x3 fMixed = CqEncodeDisplay(ffxLerp(CqDecodeDisplay(fFarOut), CqDecodeDisplay(fNearOut), fShare));
    fColorAndWeight.xyz = fMixed;
    // The history's place on the line between the two colours is held around this mix (CqExactEdgeHistory)
    const FfxFloat32x3 fD = fNearOut - fFarOut;
    const FfxFloat32 fDD = dot(fD, fD);
    fShareOut = fDD > 1e-6f ? ffxSaturate(dot(fMixed - fFarOut, fD) / fDD) : fShare;
    return 2;
}

// 399: the history of an edge pixel, after the SDK's rectification (whose box holds both surfaces at a silhouette and kept the previous
// frame's edge, stepped by the render grid): a one-surface pixel is clamped to its surface's samples (the sky beside the wall top no longer
// bleeds into it), a two-surface pixel keeps its share of the two colours within 0.12 of the exact share (TAAU, 334)
void CqExactEdgeHistory(FfxInt32 iEdge, FfxFloat32x3 fNear, FfxFloat32x3 fFar, FfxFloat32 fShare, FfxFloat32x3 fLo, FfxFloat32x3 fHi,
                        FFX_PARAMETER_INOUT FfxFloat32x3 fHistoryColor)
{
    if (iEdge == 1) {
        const FfxFloat32x3 fPad = FfxFloat32x3(0.02f, 0.01f, 0.01f);
        fHistoryColor = clamp(fHistoryColor, fLo - fPad, fHi + fPad);
    } else if (iEdge == 2) {
        const FfxFloat32x3 fD = fNear - fFar;
        const FfxFloat32 fDD = dot(fD, fD);
        if (fDD > 1e-4f) {
            const FfxFloat32 fT = dot(fHistoryColor - fFar, fD) / fDD;
            const FfxFloat32 fTc = clamp(fT, fShare - 0.12f, fShare + 0.12f);
            fHistoryColor += (fTc - fT) * fD;
        }
    }
}
#else
FfxFloat32 CqFreezeWeight(const AccumulationPassCommonParams params)
{
    return 0.0f;
}
FfxFloat32 CqParticleFreezeWeight(const AccumulationPassCommonParams params)
{
    return 0.0f;
}
FfxBoolean CqLightingFreezeFrame()
{
    return FFX_FALSE;
}
#endif


FfxFloat32 GetPxHrVelocity(FfxFloat32x2 fMotionVector)
{
    return length(fMotionVector * DisplaySize());
}
#if FFX_HALF
FFX_MIN16_F GetPxHrVelocity(FFX_MIN16_F2 fMotionVector)
{
    return length(fMotionVector * FFX_MIN16_F2(DisplaySize()));
}
#endif

void Accumulate(const AccumulationPassCommonParams params, FFX_PARAMETER_INOUT FfxFloat32x3 fHistoryColor, FfxFloat32x3 fAccumulation, FFX_PARAMETER_IN FfxFloat32x4 fUpsampledColorAndWeight)
{
    // Aviod invalid values when accumulation and upsampled weight is 0
    fAccumulation = ffxMax(FSR2_EPSILON.xxx, fAccumulation + fUpsampledColorAndWeight.www);

#if FFX_FSR2_OPTION_HDR_COLOR_INPUT
    //YCoCg -> RGB -> Tonemap -> YCoCg (Use RGB tonemapper to avoid color desaturation)
    fUpsampledColorAndWeight.xyz = RGBToYCoCg(Tonemap(YCoCgToRGB(fUpsampledColorAndWeight.xyz)));
    fHistoryColor = RGBToYCoCg(Tonemap(YCoCgToRGB(fHistoryColor)));
#endif

    const FfxFloat32x3 fAlpha = fUpsampledColorAndWeight.www / fAccumulation;
    fHistoryColor = ffxLerp(fHistoryColor, fUpsampledColorAndWeight.xyz, fAlpha);

    fHistoryColor = YCoCgToRGB(fHistoryColor);

#if FFX_FSR2_OPTION_HDR_COLOR_INPUT
    fHistoryColor = InverseTonemap(fHistoryColor);
#endif
}

void RectifyHistory(
    const AccumulationPassCommonParams params,
    RectificationBox clippingBox,
    FFX_PARAMETER_INOUT FfxFloat32x3 fHistoryColor,
    FFX_PARAMETER_INOUT FfxFloat32x3 fAccumulation,
    FfxFloat32 fLockContributionThisFrame,
    FfxFloat32 fTemporalReactiveFactor,
    FfxFloat32 fLumaInstabilityFactor)
{
    FfxFloat32 fScaleFactorInfluence = ffxMin(20.0f, ffxPow(FfxFloat32(1.0f / length(DownscaleFactor().x * DownscaleFactor().y)), 3.0f));
    // Conqueror Engine change (native AA): the box scale above is 1 (tightest) at 1:1, so sub-pixel lines missed by the current
    // jitter sample were clipped out of the history every few frames. At ratios near 1:1 the box is widened to 3 while still;
    // velocity, depth clip and the accumulation mask shrink it back to 1 exactly as before
    // Completely still (zero motion): 6, so a sub-pixel line that the current jitter sample misses stays in the history
    const FfxFloat32 fNativeBox = ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f);
    fScaleFactorInfluence = ffxMax(fScaleFactorInfluence, ffxLerp(ffxLerp(1.0f, 3.0f, fNativeBox), 6.0f, fNativeBox * FfxFloat32(params.fHrVelocity < 0.001f)));

    const FfxFloat32 fVecolityFactor = ffxSaturate(params.fHrVelocity / 20.0f);
    const FfxFloat32 fBoxScaleT = ffxMax(params.fDepthClipFactor, ffxMax(params.fAccumulationMask, fVecolityFactor));
    FfxFloat32 fBoxScale = ffxLerp(fScaleFactorInfluence, 1.0f, fBoxScaleT);

    FfxFloat32x3 fScaledBoxVec = clippingBox.boxVec * fBoxScale;
    FfxFloat32x3 boxMin = clippingBox.boxCenter - fScaledBoxVec;
    FfxFloat32x3 boxMax = clippingBox.boxCenter + fScaledBoxVec;
    FfxFloat32x3 boxCenter = clippingBox.boxCenter;
    FfxFloat32 boxVecSize = length(clippingBox.boxVec);

    // Conqueror Engine change (native AA, still camera): the variance box was always cut to the min/max of this frame's 3x3
    // samples, so whatever box scale was used, a sub-pixel line missed by the current jitter sample fell outside and was
    // clipped (and the accumulation dropped to 0.1). With zero motion near 1:1 only the variance box is used: in flat areas it
    // stays tight (light changes are still clipped), at thin features it keeps the line in the history
    // Moving near 1:1 the cut caused the same loss every frame (sub-pixel gaps blinked while walking): it now fades in with
    // velocity only (fully back from 20 px / frame), depth clip and the accumulation mask, like the box scale itself
    const FfxFloat32 fStillNative = fNativeBox * (1.0f - fBoxScaleT);
    boxMin = ffxLerp(ffxMax(clippingBox.aabbMin, boxMin), boxMin, fStillNative);
    boxMax = ffxLerp(ffxMin(clippingBox.aabbMax, boxMax), boxMax, fStillNative);

    if (any(FFX_GREATER_THAN(boxMin, fHistoryColor)) || any(FFX_GREATER_THAN(fHistoryColor, boxMax))) {

        const FfxFloat32x3 fClampedHistoryColor = clamp(fHistoryColor, boxMin, boxMax);

        FfxFloat32x3 fHistoryContribution = ffxMax(fLumaInstabilityFactor, fLockContributionThisFrame).xxx;
        
        const FfxFloat32 fReactiveFactor = params.fDilatedReactiveFactor;
        const FfxFloat32 fReactiveContribution = 1.0f - ffxPow(fReactiveFactor, 1.0f / 2.0f);
        fHistoryContribution *= fReactiveContribution;

        // Scale history color using rectification info, also using accumulation mask to avoid potential invalid color protection
        fHistoryColor = ffxLerp(fClampedHistoryColor, fHistoryColor, ffxSaturate(fHistoryContribution));

        // Scale accumulation using rectification info
        const FfxFloat32x3 fAccumulationMin = ffxMin(fAccumulation, FFX_BROADCAST_FLOAT32X3(0.1f));
        // Conqueror Engine change (native AA, moving): every clip dropped the accumulation to 0.1, so in the frames whose jitter
        // missed a sub-pixel gap the gap was clipped and replaced by this frame's sample almost completely: the gaps between the
        // cubes blinked while walking. Near 1:1, and while moving at upscaling ratios, a small excursion (a sub-pixel detail, < 0.04 in YCoCg) keeps the accumulation
        // (the history is still clipped, as in TAA); a large one (a tracer or flash that just vanished, a missed disocclusion)
        // still drops it, so new and vanished bright objects are not dimmed or smeared
        const FfxFloat32 fExcursion = length(fHistoryColor - fClampedHistoryColor);
        const FfxFloat32 fNativeKeep = ffxLerp(ffxSaturate(params.fHrVelocity * 10.0f), 1.0f, ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f)) * (1.0f - ffxMax(params.fDepthClipFactor, params.fAccumulationMask)) * (1.0f - smoothstep(0.04f, 0.12f, fExcursion));
        fAccumulation = ffxLerp(fAccumulationMin, fAccumulation, ffxSaturate(ffxMax(fHistoryContribution, FFX_BROADCAST_FLOAT32X3(fNativeKeep))));
    }
}

void WriteUpscaledOutput(FfxInt32x2 iPxHrPos, FfxFloat32x3 fUpscaledColor)
{
    StoreUpscaledOutput(iPxHrPos, fUpscaledColor);
}

void FinalizeLockStatus(const AccumulationPassCommonParams params, FfxFloat32x2 fLockStatus, FfxFloat32 fUpsampledWeight)
{
    // we expect similar motion for next frame
    // kill lock if that location is outside screen, avoid locks to be clamped to screen borders
    FfxFloat32x2 fEstimatedUvNextFrame = params.fHrUv - params.fMotionVector;
    if (IsUvInside(fEstimatedUvNextFrame) == false) {
        KillLock(fLockStatus);
    }
    else {
        // Decrease lock lifetime
        const FfxFloat32 fLifetimeDecreaseLanczosMax = FfxFloat32(JitterSequenceLength()) * FfxFloat32(fAverageLanczosWeightPerFrame);
        const FfxFloat32 fLifetimeDecrease = FfxFloat32(fUpsampledWeight / fLifetimeDecreaseLanczosMax);
        fLockStatus[LOCK_LIFETIME_REMAINING] = ffxMax(FfxFloat32(0), fLockStatus[LOCK_LIFETIME_REMAINING] - fLifetimeDecrease);
    }

    StoreLockStatus(params.iPxHrPos, fLockStatus);
}


FfxFloat32x3 ComputeBaseAccumulationWeight(const AccumulationPassCommonParams params, FfxFloat32 fThisFrameReactiveFactor, FfxBoolean bInMotionLastFrame, FfxFloat32 fUpsampledWeight, LockState lockState, FfxFloat32 fLumaInstabilityFactor, FfxFloat32 fStillFrames, FfxFloat32 fStillFloor)
{
    // Always assume max accumulation was reached
    // Conqueror Engine change (native AA): at a 1:1 render/display ratio every output pixel gets a current-frame sample within
    // half a pixel, its Lanczos weight is ~1, so a history weight of 1 blended 50% of each jittered frame in and the jitter
    // pattern stayed visible on thin features even with a still camera. The history weight rises to 8 as the ratio approaches
    // 1:1; upscaling ratios (render <= 70% of display) keep the SDK value. Motion still lowers it below (velocity terms)
    const FfxFloat32 fNativeT = ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f);
    // With a completely still camera (zero motion) the history weight near 1:1 rises further, to 24, as in a still TAA; a
    // light change still clips the history in RectifyHistory, which then drops the accumulation, so flashes are not dimmed
    const FfxFloat32 fStillT = fNativeT * FfxFloat32(params.fHrVelocity < 0.001f);
    // Conqueror Engine change (native AA, still camera): a sample weighs about 0.06 here, so a fixed history weight of 24 blends 0.25% of
    // each frame and the image took 10 seconds to settle after moving (the gaps between the cubes slowly grew darker). The history weight
    // now follows the samples gathered since the pixel stopped: an average of those frames, 15% of the new frame at most
    const FfxFloat32 fStillBase = ffxMin(24.0f, fUpsampledWeight * ffxMax(fStillFrames, fStillFloor));
    FfxFloat32 fBaseAccumulation = ffxLerp(ffxLerp(fMaxAccumulationLanczosWeight, 8.0f, fNativeT), fStillBase, fStillT) * FfxFloat32(params.bIsExistingSample) * (1.0f - fThisFrameReactiveFactor) * (1.0f - params.fDepthClipFactor);

    fBaseAccumulation = ffxMin(fBaseAccumulation, ffxLerp(fBaseAccumulation, fUpsampledWeight * 10.0f, ffxMax(FfxFloat32(bInMotionLastFrame), ffxSaturate(params.fHrVelocity * FfxFloat32(10)))));

    fBaseAccumulation = ffxMin(fBaseAccumulation, ffxLerp(fBaseAccumulation, fUpsampledWeight, ffxSaturate(params.fHrVelocity / FfxFloat32(20))));

    // Conqueror Engine change: a flickering pixel (luma instability: a sub-pixel detail drawn only in some jitter frames, its history
    // kept unclipped) keeps a high history weight, like TAA's flicker hold, so the held detail averages over the whole jitter cycle
    // instead of following each frame (16 near 1:1; 4 at upscaling ratios, where the history is denser, and only while moving)
    const FfxFloat32 fHoldT = ffxLerp(ffxSaturate(params.fHrVelocity * 10.0f), 1.0f, ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f)) * fLumaInstabilityFactor * FfxFloat32(params.bIsExistingSample) * (1.0f - params.fDepthClipFactor) * (1.0f - params.fAccumulationMask);
    fBaseAccumulation = ffxMax(fBaseAccumulation, ffxLerp(4.0f, 16.0f, ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f)) * fHoldT);
    return fBaseAccumulation.xxx;
}

FfxFloat32 ComputeLumaInstabilityFactor(const AccumulationPassCommonParams params, RectificationBox clippingBox, FfxFloat32 fThisFrameReactiveFactor, FfxFloat32 fLuminanceDiff, FfxBoolean bCqFreeze)
{
    const FfxFloat32 fUnormThreshold = 1.0f / 255.0f;
    const FfxInt32 N_MINUS_1 = 0;
    const FfxInt32 N_MINUS_2 = 1;
    const FfxInt32 N_MINUS_3 = 2;
    const FfxInt32 N_MINUS_4 = 3;

    FfxFloat32 fCurrentFrameLuma = clippingBox.boxCenter.x;

#if FFX_FSR2_OPTION_HDR_COLOR_INPUT
    fCurrentFrameLuma = fCurrentFrameLuma / (1.0f + ffxMax(0.0f, fCurrentFrameLuma));
#endif

    fCurrentFrameLuma = round(fCurrentFrameLuma * 255.0f) / 255.0f;

    const FfxBoolean bSampleLumaHistory = (ffxMax(ffxMax(params.fDepthClipFactor, params.fAccumulationMask), fLuminanceDiff) < 0.1f) && (params.bIsNewSample == false);
    FfxFloat32x4 fCurrentFrameLumaHistory = bSampleLumaHistory ? SampleLumaHistory(params.fReprojectedHrUv) : FFX_BROADCAST_FLOAT32X4(0.0f);

    FfxFloat32 fLumaInstability = 0.0f;
    FfxFloat32 fDiffs0 = (fCurrentFrameLuma - fCurrentFrameLumaHistory[N_MINUS_1]);

    FfxFloat32 fMin = abs(fDiffs0);

    if (fMin >= fUnormThreshold)
    {
        for (int i = N_MINUS_2; i <= N_MINUS_4; i++) {
            FfxFloat32 fDiffs1 = (fCurrentFrameLuma - fCurrentFrameLumaHistory[i]);

            if (sign(fDiffs0) == sign(fDiffs1)) {
                
                // Scale difference to protect historically similar values
                const FfxFloat32 fMinBias = 1.0f;
                fMin = ffxMin(fMin, abs(fDiffs1) * fMinBias);
            }
        }

        const FfxFloat32 fBoxSize = clippingBox.boxVec.x;
        const FfxFloat32 fBoxSizeFactor = ffxPow(ffxSaturate(fBoxSize / 0.1f), 6.0f);

        fLumaInstability = FfxFloat32(fMin != abs(fDiffs0)) * fBoxSizeFactor;
        // Conqueror Engine change (native AA): the box size factor above only protects high contrast neighbourhoods, but in the
        // frames whose jitter misses a sub-pixel gap the 3x3 box is flat and the gap was clipped away (blinking while walking).
        // Near 1:1 (at upscaling ratios only while moving) a pixel also counts as unstable when at least two of the last four frames differ from this one in the same
        // direction (the detail keeps coming and going) and the change is small (< 0.08: a tracer or muzzle flash that lit the
        // pixel for one frame differs a lot, in one frame only, and is not held)
        FfxInt32 iDiffer = 0;
        for (int i = N_MINUS_1; i <= N_MINUS_4; i++) {
            const FfxFloat32 fD = fCurrentFrameLuma - fCurrentFrameLumaHistory[i];
            iDiffer += (sign(fD) == sign(fDiffs0) && abs(fD) > 2.0f * fUnormThreshold) ? 1 : 0;
        }
        const FfxFloat32 fNativeFlicker = ffxLerp(ffxSaturate(params.fHrVelocity * 10.0f), 1.0f, ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f)) * FfxFloat32(fMin != abs(fDiffs0)) * FfxFloat32(iDiffer >= 2) * FfxFloat32(abs(fDiffs0) < 0.08f);
        fLumaInstability = ffxMax(fLumaInstability, fNativeFlicker);
        fLumaInstability = FfxFloat32(fLumaInstability > fUnormThreshold);

        fLumaInstability *= 1.0f - ffxMax(params.fAccumulationMask, ffxPow(fThisFrameReactiveFactor, 1.0f / 6.0f));
    }

    //shift history
    fCurrentFrameLumaHistory[N_MINUS_4] = fCurrentFrameLumaHistory[N_MINUS_3];
    fCurrentFrameLumaHistory[N_MINUS_3] = fCurrentFrameLumaHistory[N_MINUS_2];
    fCurrentFrameLumaHistory[N_MINUS_2] = fCurrentFrameLumaHistory[N_MINUS_1];
    fCurrentFrameLumaHistory[N_MINUS_1] = fCurrentFrameLuma;

    // Conqueror Engine change (354): a frozen pixel keeps its luma history (the flash frame is not a flicker)
    if (!bCqFreeze) {
        StoreLumaHistory(params.iPxHrPos, fCurrentFrameLumaHistory);
    }

    return fLumaInstability * FfxFloat32(fCurrentFrameLumaHistory[N_MINUS_4] != 0);
}

FfxFloat32 ComputeTemporalReactiveFactor(const AccumulationPassCommonParams params, FfxFloat32 fTemporalReactiveFactor)
{
    FfxFloat32 fNewFactor = ffxMin(0.99f, fTemporalReactiveFactor);

    // Conqueror Engine change: from 1 px / frame of motion every pixel became 0.4 reactive, which cut the history weight, the lock
    // lifetime and the instability protection of thin details on every moving frame. The motion term is off at every ratio; moving
    // objects and shadows keep their reactive masks and depth clip
    fNewFactor = ffxMax(fNewFactor, ffxLerp(fNewFactor, 0.0f, ffxSaturate(params.fHrVelocity)));

    fNewFactor = ffxMax(fNewFactor * fNewFactor, ffxMax(params.fDepthClipFactor * 0.1f, params.fDilatedReactiveFactor));

    // Force reactive factor for new samples
    fNewFactor = params.bIsNewSample ? 1.0f : fNewFactor;

    if (ffxSaturate(params.fHrVelocity * 10.0f) >= 1.0f) {
        fNewFactor = ffxMax(FSR2_EPSILON, fNewFactor) * -1.0f;
    }
    
    return fNewFactor;
}

AccumulationPassCommonParams InitParams(FfxInt32x2 iPxHrPos)
{
    AccumulationPassCommonParams params;

    params.iPxHrPos = iPxHrPos;
    const FfxFloat32x2 fHrUv = (iPxHrPos + 0.5f) / DisplaySize();
    params.fHrUv = fHrUv;
    
    const FfxFloat32x2 fLrUvJittered = fHrUv + Jitter() / RenderSize();
    params.fLrUv_HwSampler = ClampUv(fLrUvJittered, RenderSize(), MaxRenderSize());

    params.fMotionVector = GetMotionVector(iPxHrPos, fHrUv);
    params.fHrVelocity = GetPxHrVelocity(params.fMotionVector);

    ComputeReprojectedUVs(params, params.fReprojectedHrUv, params.bIsExistingSample);

    params.fDepthClipFactor = ffxSaturate(SampleDepthClip(params.fLrUv_HwSampler));
    
    const FfxFloat32x2 fDilatedReactiveMasks = SampleDilatedReactiveMasks(params.fLrUv_HwSampler);
    params.fDilatedReactiveFactor = fDilatedReactiveMasks.x;
    params.fAccumulationMask = fDilatedReactiveMasks.y;
    params.bIsResetFrame = (0 == FrameIndex());

    params.bIsNewSample = (params.bIsExistingSample == false || params.bIsResetFrame);

    return params;
}

void Accumulate(FfxInt32x2 iPxHrPos)
{
    const AccumulationPassCommonParams params = InitParams(iPxHrPos);

    FfxFloat32x3 fHistoryColor = FfxFloat32x3(0, 0, 0);
    FfxFloat32x2 fLockStatus;
    InitializeNewLockSample(fLockStatus);

    FfxFloat32 fTemporalReactiveFactor = 0.0f;
    FfxBoolean bInMotionLastFrame = FFX_FALSE;
    FfxFloat32 fStillFrames = 0.0f;
    FfxFloat32 fCqZoomAge = -1.0f;   // 369: still frames since a zoom ended at this pixel (0: the last frame was magnified); -1: none
    LockState lockState = { FFX_FALSE , FFX_FALSE };
    if (params.bIsExistingSample && !params.bIsResetFrame) {
        ReprojectHistoryColor(params, fHistoryColor, fTemporalReactiveFactor, bInMotionLastFrame, fStillFrames);
#if defined(FFX_GLSL)
        // Conqueror Engine change (369): a zoom leaves its state in the history alpha, negative (in motion) with an integer part k >= 1
        // (moving frames have 0): k = 1 after a magnified frame, k = n + 1 in the n-th still frame after it (see the end of this pass)
        if (bInMotionLastFrame && fStillFrames >= 1.0f) {
            fCqZoomAge = fStillFrames - 1.0f;
            fStillFrames = fCqZoomAge;
            bInMotionLastFrame = (fCqZoomAge < 0.5f);
        }
#endif
        lockState = ReprojectHistoryLockStatus(params, fLockStatus);
#if defined(FFX_GLSL)
        fHistoryColor = RGBToYCoCg(ffxMax(YCoCgToRGB(fHistoryColor) + CqFogDelta(iPxHrPos), FfxFloat32x3(0.0f, 0.0f, 0.0f)));   // 367
#endif
    }

    FfxFloat32 fThisFrameReactiveFactor = ffxMax(params.fDilatedReactiveFactor, fTemporalReactiveFactor);

    // A history that was reactive in the last frames (a flame or tracer sprite that is gone now) is not frozen: freezing kept the
    // vanished sprite in the history, and its outline stayed on the wall for several frames
    // Read without filtering, so that the still-frame count survives exactly
    const FfxFloat32 fCqReprojectedAlpha = LoadHistory(clamp(FfxInt32x2(params.fReprojectedHrUv * FfxFloat32x2(DisplaySize())), FfxInt32x2(0, 0), FfxInt32x2(DisplaySize()) - 1)).w;
    // The temporal reactive fraction of the history pixel (read without filtering: a filtered read mixes the still-frame counts of
    // neighbouring pixels into the fraction). In RGBA16F it keeps only strong recent reactivity once a pixel has been still for a while
    // (0.25 steps above 256 still frames), which is what is wanted here: thin smoke that drifted over the surface does not stop it from
    // freezing, a sprite that covered the pixel a frame ago does
    FfxFloat32 fCqHistoryReactive = 0.0f;
    if (CqLightingFreezeFrame() && params.bIsExistingSample) {
        const FfxFloat32 fEncoded = abs(fCqReprojectedAlpha);
        fCqHistoryReactive = ffxSaturate(fEncoded - floor(fEncoded));
    }
    const FfxFloat32 fCqFreeze = ffxMax(CqFreezeWeight(params) * (1.0f - smoothstep(0.005f, 0.02f, fCqHistoryReactive)), CqParticleFreezeWeight(params));
    // Locks, luma history and the stored alpha follow the dominant side; the colour is blended
    const FfxBoolean bCqFreeze = fCqFreeze > 0.5f;
    const FfxFloat32x3 fCqFrozenColor = YCoCgToRGB(fHistoryColor);
    // Conqueror Engine change (354): the alpha the history had, stored back unchanged for a frozen pixel
    const FfxFloat32x2 fCqLockStatusBefore = fLockStatus;

    FfxFloat32 fLuminanceDiff = 0.0f;
    FfxFloat32 fLockContributionThisFrame = 0.0f;
    UpdateLockStatus(params, fThisFrameReactiveFactor, lockState, fLockStatus, fLockContributionThisFrame, fLuminanceDiff);
    if (bCqFreeze) {
        fLockStatus = fCqLockStatusBefore;
    }

    // Load upsampled input color
    RectificationBox clippingBox;
    FfxInt32 fCqEdge = 0;
    FfxFloat32x3 fCqEdgeNear = FfxFloat32x3(0.0f, 0.0f, 0.0f), fCqEdgeFar = fCqEdgeNear, fCqEdgeLo = fCqEdgeNear, fCqEdgeHi = fCqEdgeNear;
    FfxFloat32 fCqEdgeShare = 1.0f;
    FfxFloat32x4 fUpsampledColorAndWeight = ComputeUpsampledColorAndWeight(params, clippingBox, fThisFrameReactiveFactor);
#if defined(FFX_GLSL)
    if (CqSkyMovingPixel(params)) {
        fUpsampledColorAndWeight = CqSkyUpsample(params);   // 366
    }
    fCqEdge = CqExactEdge(params, fThisFrameReactiveFactor, fUpsampledColorAndWeight, fCqEdgeNear, fCqEdgeFar, fCqEdgeShare, fCqEdgeLo, fCqEdgeHi);   // 399
#endif
    
    const FfxFloat32 fLumaInstabilityFactor = ComputeLumaInstabilityFactor(params, clippingBox, fThisFrameReactiveFactor, fLuminanceDiff, bCqFreeze);


    FfxFloat32 fCqMagnify = 0.0f;
    FfxFloat32 fCqStillFrames = fStillFrames, fCqStillFloor = 5.67f;
#if defined(FFX_GLSL)
    fCqMagnify = CqMagnify(params.iPxHrPos);
    // 369: the still frames after a zoom: the history is the zoom's magnified (soft) image, and the still path gave it 85 % from the
    // first still frame (the cubes stayed soft for 10-15 frames). Here the new frames weigh 1/3, 1/4 ... as in native TAA after a camera
    // motion, until the usual still weight is reached (starting at 1/2 was sharper still but the first still frame's single jittered
    // sample left more pixels off the settled image than before)
    if (fCqZoomAge >= 0.0f && params.fHrVelocity < 0.001f) {
        fCqStillFrames = fStillFrames + 2.0f;
        fCqStillFloor = 1.0f;
    }
#endif
    FfxFloat32x3 fAccumulation = ComputeBaseAccumulationWeight(params, fThisFrameReactiveFactor, bInMotionLastFrame, fUpsampledColorAndWeight.w, lockState, fLumaInstabilityFactor, fCqStillFrames, fCqStillFloor);
#if defined(FFX_GLSL)
    // Conqueror Engine change (369): zooming in (mouse wheel, walking toward the pyramid, aiming) the history saw the surface smaller
    // than this frame: resampled to the larger image it lacks the detail and blurs. FSR AA kept it at 85-96 % and the cubes stayed
    // soft for 10-15 frames after the zoom stopped (sharpness 92 % of the settled image). As in native TAA and TAAU, the history's share
    // falls with the magnification: blended history is at most ~12 % magnified on average. Slow approach (< 1 % a frame) barely changes
    {
        const FfxFloat32 fCqNativeT = ffxSaturate((DownscaleFactor().x - 0.7f) / 0.3f);
        if (fCqMagnify > 0.0f && fCqNativeT > 0.0f) {
            // only a zoom (mouse wheel, aiming: more than 3-6 % a frame); walking toward a surface (1-3 % a frame) keeps the history as
            // before (a lower share there made the walk 3.5 % less steady against SSAA)
            const FfxFloat32 fCqShare = ffxLerp(1.0f, CQ_MAGNIFY_K / (CQ_MAGNIFY_K + fCqMagnify), fCqNativeT * smoothstep(0.03f, 0.06f, fCqMagnify));
            fAccumulation = ffxMin(fAccumulation, FFX_BROADCAST_FLOAT32X3(fUpsampledColorAndWeight.w * fCqShare / ffxMax(1.0f - fCqShare, 1e-3f)));
        }
    }
#endif

    if (params.bIsNewSample) {
        fHistoryColor = YCoCgToRGB(fUpsampledColorAndWeight.xyz);
    }
    else {
        RectifyHistory(params, clippingBox, fHistoryColor, fAccumulation, fLockContributionThisFrame, fThisFrameReactiveFactor, fLumaInstabilityFactor);
#if defined(FFX_GLSL)
        // A one-surface pixel only while the camera moves (as TAAU's exact clamps): standing still the jittered frames each see a different
        // part of the surface's detail, and clamping to one frame's samples made the still image flicker. A two-surface pixel always: FSR
        // 2's locks keep a thin edge row's history, and a still image kept the stepped edge it had when the camera stopped
        if (!bCqFreeze && (fCqEdge == 2 || cbCq.iCqCameraMoving != 0)) {
            CqExactEdgeHistory(fCqEdge, fCqEdgeNear, fCqEdgeFar, fCqEdgeShare, fCqEdgeLo, fCqEdgeHi, fHistoryColor);   // 399
        }
#endif

        Accumulate(params, fHistoryColor, fAccumulation, fUpsampledColorAndWeight);
    }
    // Conqueror Engine change (354): shown as accumulated; stored with the reprojected history unchanged (no rectification, no blend)
    // as far as the pixel is frozen
    FfxFloat32x3 fCqOutputColor = fHistoryColor;
    if (!params.bIsNewSample) {
        fHistoryColor = ffxLerp(fHistoryColor, fCqFrozenColor, fCqFreeze);
    }

    fHistoryColor = UnprepareRgb(fHistoryColor, Exposure());
    fCqOutputColor = UnprepareRgb(fCqOutputColor, Exposure());

    FinalizeLockStatus(params, fLockStatus, fUpsampledColorAndWeight.w);

    // Get new temporal reactive factor
    fTemporalReactiveFactor = ComputeTemporalReactiveFactor(params, fThisFrameReactiveFactor);

    // Conqueror Engine change: alpha = sign (in motion) x (still frames + reactive factor), see ReprojectHistoryColor
    const FfxFloat32 fStillNow = FfxFloat32(params.fHrVelocity < 0.001f && DownscaleFactor().x > 0.7f) * ffxMin(fStillFrames + 1.0f, 400.0f);
    FfxFloat32 fStoredAlpha = (fTemporalReactiveFactor < 0.0f ? -1.0f : 1.0f) * (ffxMin(abs(fTemporalReactiveFactor), 0.99f) + fStillNow);
#if defined(FFX_GLSL)
    // 369: zoom state (see the decoding after ReprojectHistoryColor): a magnified moving frame stores k = 1, the restart frames after
    // it k = n + 1 until the restart weight reaches the usual still floor (5.67 frames), then the plain still count
    if (DownscaleFactor().x > 0.7f && !params.bIsNewSample) {
        const FfxFloat32 fCqFraction = ffxMin(abs(fTemporalReactiveFactor), 0.99f);
        if (params.fHrVelocity >= 0.001f && fCqMagnify > 0.03f) {
            fStoredAlpha = -(fCqFraction + 1.0f);
        } else if (params.fHrVelocity < 0.001f && fCqZoomAge >= 0.0f && fCqZoomAge + 3.0f < 5.67f) {
            fStoredAlpha = -(fCqFraction + fCqZoomAge + 2.0f);
        }
    }
#endif
    if (bCqFreeze) {
        fStoredAlpha = fCqReprojectedAlpha;   // frozen: the history's alpha unchanged
    }
    StoreInternalColorAndWeight(iPxHrPos, FfxFloat32x4(fHistoryColor, fStoredAlpha));

    // Output final color when RCAS is disabled
#if FFX_FSR2_OPTION_APPLY_SHARPENING == 0
    WriteUpscaledOutput(iPxHrPos, fCqOutputColor);
#endif
    StoreNewLocks(iPxHrPos, 0);
}

#endif // FFX_FSR2_ACCUMULATE_H
