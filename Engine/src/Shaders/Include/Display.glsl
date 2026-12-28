#include "Include/Tonemap.glsl"
// The display chain of Composite.cqsh (ambient occlusion, bloom, exposure, tone mapping, grading, vignette, grain, dither) and its settings, for every pass that
// has to know what a scene colour looks like on the screen (SunLit.cqsh). Needs u_Depth, Include/Common.glsl and Include/SceneDepth.glsl; PostProcessStack::SetDisplayUniforms
uniform int u_UseAO = 0;
uniform int u_AOIndirectOnly = 0;
uniform sampler2D u_ToeCoverage;      // 356: native TAA's accumulated geometry coverage (the Neutral tone mapper's floor is not applied to the sky)
uniform int u_HasToeCoverage = 0;
uniform float u_Exposure = 1.0;        // linear multiplier
uniform sampler2D u_AutoExposure;      // 1x1: the adapted mean log luminance
uniform int u_UseAutoExposure = 0;
uniform vec2 u_AutoExposureRange = vec2(-3.0, 3.0);   // EV
uniform float u_AutoExposureCompensation = 0.0;
uniform int u_Tonemapper = 1;          // 0 none, 1 neutral, 2 ACES, 3 AgX, 4 Reinhard
uniform int u_LitScene = 1;            // 1: there is lit 3D content, 0: a pure 2D scene (sprites / tiles / UI)

uniform int u_UseGrading = 0;
uniform float u_Contrast = 1.0;
uniform float u_Saturation = 1.0;
uniform vec3 u_WhiteBalance = vec3(1.0);
uniform vec3 u_Lift = vec3(0.0);
uniform vec3 u_Gamma = vec3(1.0);
uniform vec3 u_Gain = vec3(1.0);

uniform int u_UseVignette = 0;
uniform float u_VignetteIntensity = 0.3;
uniform float u_VignetteSmoothness = 0.4;
uniform vec3 u_VignetteColor = vec3(0.0);

uniform int u_UseGrain = 0;
uniform float u_GrainIntensity = 0.15;
uniform float u_Time = 0.0;
uniform vec2 u_ScreenSize;
uniform float u_DitherOffset = 0.0;   // 336: the shift of the dither pattern (5.588238 x the frame index; 0 while the camera is still)
uniform int u_BackgroundExchange = 0;

vec3 Tonemap(vec3 c, float toe)
{
    if (u_Tonemapper == 1) return TonemapNeutral(c, toe);
    if (u_Tonemapper == 2) return TonemapACES(c);
    if (u_Tonemapper == 3) return TonemapAgX(c);
    if (u_Tonemapper == 4) return c / (1.0 + Luminance(c));
    return clamp(c, 0.0, 1.0);
}

// HDR scene colour -> display (sRGB): ambient occlusion, bloom, exposure, tone mapping, grading, vignette, grain, dither
vec3 Display(vec3 color, float ao, vec3 indirect, vec3 bloom, vec2 uv)
{
    if (u_UseAO == 1)
    {
        if (u_AOIndirectOnly == 1)
            color = max(color - indirect * (1.0 - ao), vec3(0.0));
        else
            color *= ao;
    }
    color += bloom;

    color *= u_Exposure;
    if (u_UseAutoExposure == 1)
    {
        // The exposure that brings the mean luminance to middle grey (0.18), within the EV range
        float avgLum = exp(texture(u_AutoExposure, vec2(0.5)).r);
        float ev = clamp(log2(0.18 / max(avgLum, 1e-5)), u_AutoExposureRange.x, u_AutoExposureRange.y);
        color *= exp2(ev + u_AutoExposureCompensation);
    }

    if (u_UseGrading == 1)
        color *= u_WhiteBalance;

    // Background pixels stay at 1.0 in the depth buffer (the sky is drawn with LEQUAL without writing
    // depth)
    if (u_Tonemapper == 1 && u_LitScene == 0)
        color = clamp(color, 0.0, 1.0);
    else
    {
        // The floor only for geometry: after the temporal resolve (native TAA) an edge pixel is the time-averaged colour of two
        // surfaces, and so is its share, with the same accumulation (356); otherwise this frame's depth
        float toe = 0.0;
        if (u_Tonemapper == 1 && u_BackgroundExchange == 0)
            toe = u_HasToeCoverage == 1 ? clamp(texture(u_ToeCoverage, uv).r, 0.0, 1.0) : (CQ_SCENE_DEPTH(texture(u_Depth, uv).r) < 0.99999 ? 1.0 : 0.0);
        color = Tonemap(color, toe);
    }

    if (u_UseGrading == 1)
    {
        // Lift / Gamma / Gain (ASC-CDL-like, applied close to display space)
        color = max(color * u_Gain + u_Lift * (1.0 - color), vec3(0.0));
        color = pow(color, 1.0 / max(u_Gamma, vec3(0.01)));
        // Contrast (around middle grey, log-like) and saturation
        color = (color - 0.18) * u_Contrast + 0.18;
        float luma = Luminance(color);
        color = mix(vec3(luma), color, u_Saturation);
        color = max(color, vec3(0.0));
    }

    if (u_UseVignette == 1)
    {
        vec2 d = (uv - 0.5) * vec2(u_ScreenSize.x / max(u_ScreenSize.y, 1.0), 1.0);
        float dist = length(d);
        float inner = mix(0.95, 0.15, clamp(u_VignetteIntensity, 0.0, 1.0));
        float outer = inner + max(u_VignetteSmoothness, 0.01);
        float v = smoothstep(inner, outer, dist);
        color = mix(color, u_VignetteColor, v);
    }

    vec3 srgb = LinearToSRGB(clamp(color, 0.0, 1.0));

    if (u_UseGrain == 1)
    {
        float n = InterleavedGradientNoise(gl_FragCoord.xy + fract(u_Time * 7.31) * 113.0) - 0.5;
        float lumaMask = 1.0 - abs(Luminance(srgb) * 2.0 - 1.0);
        srgb += n * u_GrainIntensity * 0.25 * (0.4 + 0.6 * lumaMask);
    }

    // A light dither against 8-bit banding. 336: while the camera moves the pattern shifts every frame (like the quantisation dither
    // in Unreal's tone mapper, GrainRandomFull with the frame number; IGN's temporal offset 5.588238 x frame, Jimenez 2014). It used
    // to be fixed to the screen: since native TAA runs before it, a ±1-level cross pattern stayed in the sky, and while walking
    // sideways the content slid over the pattern and the fine pattern flickered. The eye averages a moving pattern. With the camera
    // still the pattern is fixed (u_DitherOffset 0): the frames stay bit-identical
    srgb += (InterleavedGradientNoise(gl_FragCoord.xy + u_DitherOffset) - 0.5) / 255.0;
    return srgb;
}
