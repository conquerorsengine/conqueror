#ifndef CQ_TONEMAP_GLSL
#define CQ_TONEMAP_GLSL
// The tone mappers: the last pass of the HDR image (PostProcess/Composite.cqsh) and, with Post.HDR off, the scene's own programs
#include "Include/Common.glsl"
#include "Include/FrameData.glsl"

// Khronos PBR Neutral. The "offset" in the dark tones compensates for PBR's 4 % Fresnel specular
// contribution; so it is applied only to lit geometry, and the background (the clear colour / sky) stays the
// colour it was written in. In a pure 2D scene the neutral tone mapping is not applied at all (as in Unity
// 2D): the sprite colours are kept pixel by pixel.
vec3 TonemapNeutral(vec3 color, float toe)
{
    const float startCompression = 0.8 - 0.04;
    const float desaturation = 0.15;
    float x = min(color.r, min(color.g, color.b));
    float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset * toe;
    float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression)
        return color;
    const float d = 1.0 - startCompression;
    float newPeak = 1.0 - d * d / (peak + d - startCompression);
    color *= newPeak / peak;
    float g = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
    return mix(color, newPeak * vec3(1.0), g);
}

// ACES (Hill fit, RRT+ODT)
vec3 RRTAndODTFit(vec3 v)
{
    vec3 a = v * (v + 0.0245786) - 0.000090537;
    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
    return a / b;
}
vec3 TonemapACES(vec3 color)
{
    const mat3 ACESInput = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
    const mat3 ACESOutput = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
    color = ACESInput * color;
    color = RRTAndODTFit(color);
    return clamp(ACESOutput * color, 0.0, 1.0);
}

// AgX (Troy Sobotka; a minimal polynomial approximation)
vec3 AgxDefaultContrast(vec3 x)
{
    vec3 x2 = x * x;
    vec3 x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}
vec3 TonemapAgX(vec3 color)
{
    const mat3 agxIn = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                            0.0784335999999992, 0.878468636469772, 0.0784336,
                            0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const mat3 agxOut = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                             -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                             -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float minEv = -12.47393;
    const float maxEv = 4.026069;
    color = agxIn * max(color, vec3(1e-10));
    color = clamp(log2(color), minEv, maxEv);
    color = (color - minEv) / (maxEv - minEv);
    color = AgxDefaultContrast(color);
    color = agxOut * color;
    // The AgX output is display-encoded; convert it to linear (it is encoded to sRGB again at the
    // end)
    return SRGBToLinear(clamp(color, 0.0, 1.0));
}

// Post.HDR off: the scene is drawn for the display straight away. Exposure, tone mapper, sRGB and the dither against 8-bit banding as in Composite.cqsh.
// toe: 1 for lit geometry, 0 for what lies behind or over it (the sky, particles)
vec3 CQ_ToDisplay(vec3 color, float toe)
{
    color = max(color, vec3(0.0)) * CQ_Frame.FogParams2.z;
    int tonemapper = int(CQ_Frame.FogParams2.w + 0.5);
    if (tonemapper == 1) color = TonemapNeutral(color, toe);
    else if (tonemapper == 2) color = TonemapACES(color);
    else if (tonemapper == 3) color = TonemapAgX(color);
    else if (tonemapper == 4) color = color / (1.0 + Luminance(color));
    return LinearToSRGB(clamp(color, 0.0, 1.0)) + (InterleavedGradientNoise(gl_FragCoord.xy) - 0.5) / 255.0;
}
#endif
