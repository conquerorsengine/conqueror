// Conqueror's Engine - the PBR lighting library
// Requires: Include/Common.glsl, Include/FrameData.glsl
//
// Texture units (the same as Renderer/TextureSlots.h):
//   12 shadow atlas, 13 IBL prefilter cube, 14 BRDF LUT, 15 lightmap,
//   16-19 reflection probes, 20-21 APV, 22 planar reflection, 23-25 Ray Traced GI

#define CQ_MAX_REFLECTION_PROBES 4

uniform sampler2D u_ShadowMap;
uniform samplerCube u_IBLPrefiltered;
uniform sampler2D u_BRDFLUT;
uniform sampler2D u_Lightmap;
#ifndef CQ_TEXTURE_BUDGET_16
uniform samplerCube u_ReflectionProbes[CQ_MAX_REFLECTION_PROBES];
#endif
uniform vec4 u_ProbePositionIntensity[CQ_MAX_REFLECTION_PROBES];
uniform vec4 u_ProbeBoxMin[CQ_MAX_REFLECTION_PROBES];   // w = blend distance
uniform vec4 u_ProbeBoxMax[CQ_MAX_REFLECTION_PROBES];   // w = the mip count

#include "Include/DynamicGI.glsl"
#include "Include/Tonemap.glsl"

// Adaptive Probe Volume
#ifndef CQ_TEXTURE_BUDGET_16
uniform sampler2D u_APVPositionTex;
uniform sampler2D u_APVSHTex;
#endif
uniform int u_APVNumProbes = 0;
uniform int u_Lightmapped = 1;
// Planar Reflection (Unreal): the mirrored scene; sampled in screen space on surfaces near the plane and facing
// it
#ifndef CQ_TEXTURE_BUDGET_16
uniform sampler2D u_PlanarReflection;
#endif
uniform vec4 u_PlanarPlane = vec4(0.0, 1.0, 0.0, 0.0);
uniform vec4 u_PlanarParams = vec4(0.0);   // x on, y the distance limit to the plane, z the normal distortion, w the maximum roughness   // 0: a moving object (the ambient light from the light probes / the sky instead of the lightmap)
uniform int u_ReceiveShadows = 1;

// What this frame has. PBRPlain.cqsh (CQ_PLAIN_SURFACE) runs only in frames without any of these: folded out there
#if defined(CQ_PLAIN_SURFACE) && !defined(CQ_PLAIN_LIGHTS)
#define CQ_POINT_LIGHT_COUNT 0
#define CQ_SPOT_LIGHT_COUNT 0
#define CQ_AREA_LIGHT_COUNT 0
#else
#define CQ_POINT_LIGHT_COUNT min(CQ_Frame.AmbientParams.z, CQ_MAX_POINT_LIGHTS)
#define CQ_SPOT_LIGHT_COUNT min(CQ_Frame.AmbientParams.w, CQ_MAX_SPOT_LIGHTS)
#define CQ_AREA_LIGHT_COUNT min(CQ_Frame.DebugParams.y, CQ_MAX_AREA_LIGHTS)
#endif
#ifdef CQ_PLAIN_SURFACE
#define CQ_REFLECTION_PROBE_COUNT 0
#define CQ_LIGHTMAP_ON false
#define CQ_TRACED_GI_ON false
#else
#define CQ_REFLECTION_PROBE_COUNT CQ_Frame.FeatureFlags.w
#define CQ_LIGHTMAP_ON (CQ_Frame.FeatureFlags.y == 1 && u_Lightmapped == 1)
#define CQ_TRACED_GI_ON (CQ_Frame.GIVolume0.w > 0.0)
#endif

struct CQ_Surface
{
    vec3 Position;
    vec3 Normal;          // unit, world space
    vec3 GeometricNormal;
    vec3 Albedo;          // linear
    float Metallic;
    float Roughness;      // perceptual
    float AO;
    vec3 Emission;        // linear HDR
    float Alpha;
    vec2 LightmapUV;
    // Shading model (Unreal Shading Model): 0 Default Lit, 1 Subsurface (skin), 2 Hair, 3 Cloth
    int ShadingModel;
    vec3 SubsurfaceColor; // skin: the scatter colour, hair: the secondary highlight colour, cloth: the sheen colour
    float SubsurfaceAmount;
    vec3 Tangent;         // for hair anisotropy
};

// ---------------------------------------------------------------- BRDF

float CQ_D_GGX(float NdotH, float a)
{
    float a2 = a * a;
    float d = (NdotH * a2 - NdotH) * NdotH + 1.0;
    return a2 / (PI * d * d + 1e-7);
}

// Height-correlated Smith (Heitz 2014) - the visibility term (G / 4NL NV included)
float CQ_V_SmithGGXCorrelated(float NdotV, float NdotL, float a)
{
    float a2 = a * a;
    float lv = NdotL * sqrt(NdotV * NdotV * (1.0 - a2) + a2);
    float ll = NdotV * sqrt(NdotL * NdotL * (1.0 - a2) + a2);
    return 0.5 / (lv + ll + 1e-6);
}

vec3 CQ_F_Schlick(float VdotH, vec3 F0)
{
    return F0 + (1.0 - F0) * Pow5(1.0 - VdotH);
}

vec3 CQ_F_SchlickRoughness(float NdotV, vec3 F0, float roughness)
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * Pow5(1.0 - NdotV);
}

// Kajiya-Kay hair highlight: the component perpendicular to the tangent
float CQ_HairStrand(vec3 T, vec3 H, float exponent)
{
    float TdotH = dot(T, H);
    float sinTH = sqrt(max(1.0 - TdotH * TdotH, 0.0));
    return smoothstep(-1.0, 0.0, TdotH) * pow(sinTH, exponent);
}

// Direct light contribution (a single light)
vec3 CQ_EvaluateBRDF(CQ_Surface s, vec3 V, vec3 L, vec3 radiance, vec3 F0, vec3 energyCompensation)
{
    vec3 N = s.Normal;
    float NdotL = dot(N, L);
    if (s.ShadingModel == 1)
    {
        // Skin (Subsurface): wrapped diffuse light, the scatter colour bleeding at the shadow border, light
        // passing through from behind
        float amount = Saturate(s.SubsurfaceAmount);
        float w = 0.6 * amount;
        float wrapped = Saturate((NdotL + w) / (1.0 + w));
        float plain = Saturate(NdotL);
        vec3 bleed = s.SubsurfaceColor * max(wrapped - plain, 0.0) * 1.5;
        float transmission = pow(Saturate(dot(V, -L)), 6.0) * 0.35 * amount * (1.0 - plain);
        vec3 diffuse = s.Albedo * INV_PI * (vec3(plain) + bleed + s.SubsurfaceColor * transmission) * (1.0 - s.Metallic);
        vec3 specular = vec3(0.0);
        if (NdotL > 0.0)
        {
            vec3 H = normalize(V + L);
            float a = max(s.Roughness * s.Roughness, 0.002);
            float NdotV = max(dot(N, V), 1e-4);
            specular = CQ_D_GGX(Saturate(dot(N, H)), a) * CQ_V_SmithGGXCorrelated(NdotV, NdotL, a)
                     * CQ_F_Schlick(Saturate(dot(V, H)), F0) * energyCompensation * NdotL;
        }
        return (diffuse + specular) * radiance;
    }
    if (s.ShadingModel == 2)
    {
        // Hair (Kajiya-Kay, two shifted highlights): a soft diffuse + a bright band along the
        // tangent
        vec3 T = normalize(s.Tangent - N * dot(s.Tangent, N) + 1e-5);
        vec3 H = normalize(V + L);
        float shift = (s.SubsurfaceAmount - 0.5) * 0.3;
        vec3 T1 = normalize(T + N * shift);
        vec3 T2 = normalize(T + N * (shift - 0.15));
        float gloss = mix(400.0, 20.0, Saturate(s.Roughness));
        vec3 spec = vec3(CQ_HairStrand(T1, H, gloss)) * 0.25 + s.SubsurfaceColor * s.Albedo * CQ_HairStrand(T2, H, gloss * 0.25) * 0.35;
        float soft = Saturate(NdotL * 0.75 + 0.25);
        return (s.Albedo * INV_PI * soft + spec * Saturate(NdotL + 0.2)) * radiance;
    }
    if (NdotL <= 0.0)
        return vec3(0.0);
    if (s.ShadingModel == 3)
    {
        // Cloth: diffuse + a soft sheen at the edges, no sharp reflection
        float NdotV = max(dot(N, V), 1e-4);
        vec3 H = normalize(V + L);
        float sinNH = sqrt(max(1.0 - Pow2(Saturate(dot(N, H))), 0.0));
        float invR = 1.0 / max(s.Roughness, 0.05);
        float charlie = (2.0 + invR) * pow(sinNH, invR) / (2.0 * PI);
        float sheenVis = 1.0 / (4.0 * (NdotL + NdotV - NdotL * NdotV) + 1e-4);
        vec3 sheen = s.SubsurfaceColor * Saturate(s.SubsurfaceAmount) * charlie * sheenVis;
        return (s.Albedo * INV_PI + sheen) * radiance * NdotL;
    }
    vec3 H = normalize(V + L);
    float NdotV = max(dot(N, V), 1e-4);
    float NdotH = Saturate(dot(N, H));
    float VdotH = Saturate(dot(V, H));

    float a = max(s.Roughness * s.Roughness, 0.002);
    float D = CQ_D_GGX(NdotH, a);
    float Vis = CQ_V_SmithGGXCorrelated(NdotV, NdotL, a);
    vec3 F = CQ_F_Schlick(VdotH, F0);

    vec3 specular = D * Vis * F * energyCompensation;
    vec3 kD = (1.0 - F) * (1.0 - s.Metallic);
    vec3 diffuse = kD * s.Albedo * INV_PI;
    return (diffuse + specular) * radiance * NdotL;
}

// ---------------------------------------------------------------- Light attenuation

// A window falling softly to zero at the end of the range (UE4 style) -> no hard ring
float CQ_RangeWindow(float dist, float range)
{
    float r = dist / max(range, 1e-3);
    float r4 = r * r * r * r;
    return Pow2(Saturate(1.0 - r4));
}

float CQ_Attenuation(float dist, float range, vec3 clq)
{
    float denom = clq.x + clq.y * dist + clq.z * dist * dist;
    return CQ_RangeWindow(dist, range) / max(denom, 1e-4);
}

// ---------------------------------------------------------------- Shadows

const vec2 CQ_POISSON16[16] = vec2[](
    vec2(-0.94201624, -0.39906216), vec2(0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870), vec2(0.34495938, 0.29387760),
    vec2(-0.91588581, 0.45771432), vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543, 0.27676845), vec2(0.97484398, 0.75648379),
    vec2(0.44323325, -0.97511554), vec2(0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023), vec2(0.79197514, 0.19090188),
    vec2(-0.24188840, 0.99706507), vec2(-0.81409955, 0.91437590),
    vec2(0.19984126, 0.78641367), vec2(0.14383161, -0.14100790)
);

vec2 CQ_ShadowAtlasUV(int cascade, vec2 uv)
{
    vec4 r = CQ_Frame.CascadeRects[cascade];
    return r.xy + uv * r.zw;
}

float CQ_ShadowCascade(int cascade, vec3 worldPos, vec3 N, float NdotL, vec2 pixel)
{
    float texelWorld = CQ_Frame.CascadeTexelWorld[cascade];
    float normalBias = max(CQ_Frame.ShadowParams2.y, texelWorld * 1.0) * (1.0 - 0.5 * NdotL);
    vec3 biasedPos = worldPos + N * normalBias;

    vec4 ls = CQ_Frame.LightSpace[cascade] * vec4(biasedPos, 1.0);
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.z >= 1.0 || p.z <= 0.0 || any(lessThan(p.xy, vec2(0.0))) || any(greaterThan(p.xy, vec2(1.0))))
        return 1.0;

    // The depth bias in world units, relative to the cascade texel size (grows with the slope and the PCF kernel).
    // It used to be fixed in normalised depth: since the light frustum's depth is 8 x the cascade radius it came to
    // ~40 texels, and indoors light leaked through the wall / ceiling joins. The DepthBias setting stays as a
    // multiplier (default 0.005 = 1x).
    int quality = int(CQ_Frame.ShadowParams.z + 0.5);
    float softnessK = max(CQ_Frame.ShadowParams.w, 0.0);
    float slope = clamp(sqrt(max(1.0 - NdotL * NdotL, 0.0)) / max(NdotL, 0.08), 0.0, 6.0);
    float kernel = quality == 0 ? 0.5 : (quality == 1 ? 1.5 * softnessK : 4.0 * softnessK);
    float biasTexels = (CQ_Frame.ShadowParams2.x / 0.005) * (1.0 + slope * (0.75 + 0.5 * kernel));
    mat4 lsm = CQ_Frame.LightSpace[cascade];
    float depthRange = 2.0 / max(length(vec3(lsm[0][2], lsm[1][2], lsm[2][2])), 1e-6);
    float bias = max(biasTexels * texelWorld / depthRange, 0.00002);
    float receiver = p.z - bias;

    vec4 rect = CQ_Frame.CascadeRects[cascade];
    vec2 atlasTexel = 1.0 / vec2(textureSize(u_ShadowMap, 0));
    vec2 rectMin = rect.xy + atlasTexel;
    vec2 rectMax = rect.xy + rect.zw - atlasTexel;
    vec2 center = CQ_ShadowAtlasUV(cascade, p.xy);

    if (quality == 0)
        return receiver > texture(u_ShadowMap, clamp(center, rectMin, rectMax)).r ? 0.0 : 1.0;

    // The 16 reads of each loop below run in two groups of 8: all 16 at once need more registers than the rest of the shader (fewer pixels are then shaded
    // at the same time), one after the other they wait for each other. loopOne: 1, not known to the compiler, which would otherwise join the groups again
    int loopOne = min(textureSize(u_ShadowMap, 0).x, 1);

    // Rotate the Poisson disk per pixel -> fine noise instead of banding
    float angle = InterleavedGradientNoise(pixel) * 6.2831853;
    float ca = cos(angle), sa = sin(angle);
    mat2 rot = mat2(ca, sa, -sa, ca);

    float softness = max(CQ_Frame.ShadowParams.w, 0.0);
    float radiusTexels = 1.5 * softness;

    if (quality >= 2)
    {
        // PCSS: the blocker search -> the penumbra width
        vec2 searchRadius = 6.0 * softness * atlasTexel;
        mat2 search = mat2(rot[0] * searchRadius, rot[1] * searchRadius);
        float blockerSum = 0.0;
        float blockers = 0.0;
        for (int k = 0; k < 16 * loopOne; k += 8)
        {
#define CQ_BLOCKER_READ(i) texture(u_ShadowMap, clamp(center + search * CQ_POISSON16[k + i], rectMin, rectMax)).r
            vec4 a = vec4(CQ_BLOCKER_READ(0), CQ_BLOCKER_READ(1), CQ_BLOCKER_READ(2), CQ_BLOCKER_READ(3));
            vec4 b = vec4(CQ_BLOCKER_READ(4), CQ_BLOCKER_READ(5), CQ_BLOCKER_READ(6), CQ_BLOCKER_READ(7));
            vec4 inA = vec4(lessThan(a, vec4(receiver))), inB = vec4(lessThan(b, vec4(receiver)));
            blockerSum += dot(a, inA) + dot(b, inB);
            blockers += dot(inA + inB, vec4(1.0));
#undef CQ_BLOCKER_READ
        }
        if (blockers < 1.0)
            return 1.0;
        float avgBlocker = blockerSum / blockers;
        float penumbra = (receiver - avgBlocker) / max(avgBlocker, 1e-4);
        radiusTexels = clamp(penumbra * 220.0 * softness, 1.0, 14.0 * max(softness, 0.25));
    }

    float lit = 0.0;
    mat2 disk = mat2(rot[0] * radiusTexels * atlasTexel, rot[1] * radiusTexels * atlasTexel);
    for (int k = 0; k < 16 * loopOne; k += 8)
    {
#define CQ_SHADOW_READ(i) texture(u_ShadowMap, clamp(center + disk * CQ_POISSON16[k + i], rectMin, rectMax)).r
        vec4 a = vec4(CQ_SHADOW_READ(0), CQ_SHADOW_READ(1), CQ_SHADOW_READ(2), CQ_SHADOW_READ(3));
        vec4 b = vec4(CQ_SHADOW_READ(4), CQ_SHADOW_READ(5), CQ_SHADOW_READ(6), CQ_SHADOW_READ(7));
        lit += 8.0 - dot(vec4(lessThan(a, vec4(receiver))) + vec4(lessThan(b, vec4(receiver))), vec4(1.0));
#undef CQ_SHADOW_READ
    }
    return lit / 16.0;
}

// 1 = fully lit, 0 = full shadow
float CQ_SunShadow(vec3 worldPos, vec3 N, vec3 L, vec2 pixel)
{
#ifdef CQ_SIMPLE_FRAME   // chosen when the frame has no shadow map and no fog
    return 1.0;
#else
    if (CQ_Frame.ShadowParams.x < 0.5 || u_ReceiveShadows == 0)
        return 1.0;
    int cascadeCount = int(CQ_Frame.ShadowParams2.z + 0.5);
    if (cascadeCount <= 0)
        return 1.0;

    float viewDepth = -(CQ_Frame.View * vec4(worldPos, 1.0)).z;
    int cascade = -1;
    for (int i = 0; i < cascadeCount; ++i)
    {
        if (viewDepth < CQ_Frame.CascadeSplits[i])
        {
            cascade = i;
            break;
        }
    }
    if (cascade < 0)
        return 1.0; // outside the shadow distance

    float NdotL = Saturate(dot(N, L));
    float shadow = CQ_ShadowCascade(cascade, worldPos, N, NdotL, pixel);

    // A smooth blend at the cascade transitions (no popping)
    float fade = CQ_Frame.ShadowParams2.w;
    float split = CQ_Frame.CascadeSplits[cascade];
    if (fade > 0.0 && viewDepth > split - fade)
    {
        float t = Saturate((viewDepth - (split - fade)) / fade);
        float next = (cascade + 1 < cascadeCount) ? CQ_ShadowCascade(cascade + 1, worldPos, N, NdotL, pixel) : 1.0;
        shadow = mix(shadow, next, t);
    }

    return mix(1.0, shadow, Saturate(CQ_Frame.ShadowParams.y));
#endif
}

// ---------------------------------------------------------------- IBL

vec3 CQ_RotateSky(vec3 d)
{
    float c = CQ_Frame.IBLParams.z;
    float s = CQ_Frame.IBLParams.w;
    return vec3(c * d.x - s * d.z, d.y, s * d.x + c * d.z);
}

vec3 CQ_EvaluateSH(vec3 n)
{
    // SH L2, convolved with the cosine lobe in advance, divided by π
    vec3 r = CQ_Frame.IrradianceSH[0].rgb * 0.282095;
    r += CQ_Frame.IrradianceSH[1].rgb * 0.488603 * n.y;
    r += CQ_Frame.IrradianceSH[2].rgb * 0.488603 * n.z;
    r += CQ_Frame.IrradianceSH[3].rgb * 0.488603 * n.x;
    r += CQ_Frame.IrradianceSH[4].rgb * 1.092548 * n.x * n.y;
    r += CQ_Frame.IrradianceSH[5].rgb * 1.092548 * n.y * n.z;
    r += CQ_Frame.IrradianceSH[6].rgb * 0.315392 * (3.0 * n.z * n.z - 1.0);
    r += CQ_Frame.IrradianceSH[7].rgb * 1.092548 * n.x * n.z;
    r += CQ_Frame.IrradianceSH[8].rgb * 0.546274 * (n.x * n.x - n.y * n.y);
    return max(r, vec3(0.0));
}

vec3 CQ_AmbientDiffuse(vec3 N)
{
    int source = CQ_Frame.AmbientParams.x;
    float intensity = CQ_Frame.AmbientSkyColor.a;
    if (source == 0)
    {
        if (CQ_Frame.AmbientParams.y == 1)
            return CQ_EvaluateSH(CQ_RotateSky(N)) * intensity;
        return CQ_Frame.AmbientSkyColor.rgb * intensity;
    }
    if (source == 1)
        return CQ_Frame.AmbientSkyColor.rgb * intensity;

    // Gradient (hemisphere)
    float up = N.y;
    vec3 sky = CQ_Frame.AmbientSkyColor.rgb;
    vec3 equator = CQ_Frame.AmbientEquatorColor.rgb;
    vec3 ground = CQ_Frame.AmbientGroundColor.rgb;
    vec3 c = up >= 0.0 ? mix(equator, sky, smoothstep(0.0, 1.0, up)) : mix(equator, ground, smoothstep(0.0, 1.0, -up));
    return c * intensity;
}

// A parallax-corrected reflection direction with box projection
vec3 CQ_BoxProject(vec3 R, vec3 worldPos, vec3 boxMin, vec3 boxMax, vec3 probePos)
{
    vec3 firstPlane = (boxMax - worldPos) / R;
    vec3 secondPlane = (boxMin - worldPos) / R;
    vec3 furthest = max(firstPlane, secondPlane);
    float dist = min(min(furthest.x, furthest.y), furthest.z);
    vec3 hit = worldPos + R * dist;
    return hit - probePos;
}


// Sampler arrays are sampled only with a constant index: Direct3D 11 (SM 5.0) and some GL drivers do not
// compile a sampler array with a variable index (HLSL X3512). The loop variable is turned into a constant
// index with a switch.
#if CQ_MAX_REFLECTION_PROBES != 4
#error "CQ_SampleReflectionProbe has one case per probe: update it with CQ_MAX_REFLECTION_PROBES"
#endif
vec3 CQ_SampleReflectionProbe(int i, vec3 dir, float lod)
{
#ifdef CQ_TEXTURE_BUDGET_16
    // A GPU limited to 16 textures: the sky ambient reflection instead of the reflection probes (4
    // textures fewer)
    return textureLod(u_IBLPrefiltered, dir, lod).rgb;
#else
    switch (i)
    {
        case 0: return textureLod(u_ReflectionProbes[0], dir, lod).rgb;
        case 1: return textureLod(u_ReflectionProbes[1], dir, lod).rgb;
        case 2: return textureLod(u_ReflectionProbes[2], dir, lod).rgb;
        default: return textureLod(u_ReflectionProbes[3], dir, lod).rgb;
    }
#endif
}

// The visibility of the sky reflection (from the Ray Traced GI probes; the sky is not reflected indoors) and the surroundings'
// GI light for the share the sky cannot see (close to Lumen reflections: in a lit room a rough surface reflects the room's
// light). The reflection probes are not affected (they were captured in their own places)
float g_CQSkySpecularVisibility = 1.0;
vec3 g_CQGISpecularFill = vec3(0.0);

vec3 CQ_SpecularEnvironment(vec3 R, float roughness, vec3 worldPos)
{
    vec3 sky = vec3(0.0);
    if (CQ_Frame.AmbientParams.y == 1)
    {
        float lod = roughness * CQ_Frame.IBLParams.y;
        sky = textureLod(u_IBLPrefiltered, CQ_RotateSky(R), lod).rgb * CQ_Frame.AmbientSkyColor.a;
    }
    else
    {
        sky = CQ_AmbientDiffuse(R);
    }
    sky = sky * g_CQSkySpecularVisibility + g_CQGISpecularFill;

    int probeCount = min(CQ_REFLECTION_PROBE_COUNT, CQ_MAX_REFLECTION_PROBES);
    vec3 result = sky;
    float bestWeight = 0.0;
    for (int i = 0; i < probeCount; ++i)
    {
        vec3 bmin = u_ProbeBoxMin[i].xyz;
        vec3 bmax = u_ProbeBoxMax[i].xyz;
        float blend = max(u_ProbeBoxMin[i].w, 1e-3);
        vec3 d = min(worldPos - bmin, bmax - worldPos);
        float inside = min(min(d.x, d.y), d.z);
        if (inside <= 0.0)
            continue;
        float w = Saturate(inside / blend);
        if (w <= bestWeight)
            continue;
        vec3 dir = CQ_BoxProject(R, worldPos, bmin, bmax, u_ProbePositionIntensity[i].xyz);
        float lod = roughness * max(u_ProbeBoxMax[i].w - 1.0, 0.0);
        vec3 probe = CQ_SampleReflectionProbe(i, dir, lod) * u_ProbePositionIntensity[i].w;
        result = mix(sky, probe, w);
        bestWeight = w;
    }
    return result * CQ_Frame.IBLParams.x;
}

// ---------------------------------------------------------------- APV

#ifndef CQ_TEXTURE_BUDGET_16
// The squared distance to a light probe; far away for an invalid one and past the last
float CQ_APVDistance(int p, vec3 worldPos)
{
    vec4 pd = texelFetch(u_APVPositionTex, ivec2(min(p, u_APVNumProbes - 1), 0), 0);
    vec3 dv = pd.xyz - worldPos;
    return p < u_APVNumProbes && pd.a >= 0.5 ? dot(dv, dv) : 1e30;
}
#endif

// Light probes (Adaptive Probe Volume + Light Probe Group): the weighted SH of the nearest 8 valid probes. The probes carry all indirect
// light including the sky (convolved with the cosine lobe, divided by π; the same scale as CQ_EvaluateSH). found: was a usable probe
// found
vec3 CQ_APVIrradiance(vec3 worldPos, vec3 n, out bool found)
{
    found = false;
#if defined(CQ_TEXTURE_BUDGET_16) || defined(CQ_PLAIN_SURFACE)
    return vec3(0.0);   // A GPU limited to 16 textures: the APV is not sampled (2 textures fewer)
#else
    if (CQ_Frame.FeatureFlags.z == 0 || u_APVNumProbes == 0)
        return vec3(0.0);

    // The nearest 8 in order, in vectors (nearest first: DA.x .. DA.w, DB.x .. DB.w): a loop that indexes an array makes Direct3D keep it in
    // "indexable" registers, which every pixel of the surface pays for on Intel's integrated GPUs, with or without probes in the scene
    vec4 DA = vec4(1e20), DB = vec4(1e20);
    ivec4 IA = ivec4(-1), IB = ivec4(-1);
    // Four probes per step: read one at a time, every read waited for the one before it
    for (int first = 0; first < u_APVNumProbes; first += 4)
    {
        vec4 near4 = vec4(CQ_APVDistance(first, worldPos), CQ_APVDistance(first + 1, worldPos), CQ_APVDistance(first + 2, worldPos), CQ_APVDistance(first + 3, worldPos));
        for (int p = first; p < first + 4; ++p)
        {
            float d = near4.x;
            near4 = near4.yzww;
            if (d < DB.w)
            {
                // Every place keeps its probe when that one is nearer; the first that is not takes the new probe, the ones after it their neighbour's
                vec4 dPrevA = vec4(-1.0, DA.xyz), dPrevB = vec4(DA.w, DB.xyz);
                ivec4 iPrevA = ivec4(-1, IA.xyz), iPrevB = ivec4(IA.w, IB.xyz);
                bvec4 keepA = lessThanEqual(DA, vec4(d)), keepB = lessThanEqual(DB, vec4(d));
                bvec4 hereA = lessThanEqual(dPrevA, vec4(d)), hereB = lessThanEqual(dPrevB, vec4(d));
                DA = mix(mix(dPrevA, vec4(d), hereA), DA, keepA);
                DB = mix(mix(dPrevB, vec4(d), hereB), DB, keepB);
                IA = ivec4(keepA.x ? IA.x : hereA.x ? p : iPrevA.x, keepA.y ? IA.y : hereA.y ? p : iPrevA.y,
                           keepA.z ? IA.z : hereA.z ? p : iPrevA.z, keepA.w ? IA.w : hereA.w ? p : iPrevA.w);
                IB = ivec4(keepB.x ? IB.x : hereB.x ? p : iPrevB.x, keepB.y ? IB.y : hereB.y ? p : iPrevB.y,
                           keepB.z ? IB.z : hereB.z ? p : iPrevB.z, keepB.w ? IB.w : hereB.w ? p : iPrevB.w);
            }
        }
    }

    // The SH basis at this normal; the probes are summed already multiplied by it (nine colours do not have to be kept)
    vec4 basisA = vec4(0.282095, 0.488603 * n.y, 0.488603 * n.z, 0.488603 * n.x);
    vec4 basisB = vec4(1.092548 * n.x * n.y, 1.092548 * n.y * n.z, 0.315392 * (3.0 * n.z * n.z - 1.0), 1.092548 * n.x * n.z);
    float basisC = 0.546274 * (n.x * n.x - n.y * n.y);
    vec3 r = vec3(0.0);
    float total = 0.0;
    int loopOne = min(u_APVNumProbes, 1);
    for (int i = 0; i < 8; ++i)
    {
        int probe = IA.x;
        float w = 1.0 / (DA.x + 1e-4);
        IA = ivec4(IA.yzw, IB.x);
        IB = IB.yzww;
        DA = vec4(DA.yzw, DB.x);
        DB = DB.yzww;
        if (probe < 0)
            break;   // (the empty places are at the end)
        // Three reads at a time (loopOne: 1, not known to the compiler): the nine at once were the shader's largest use of registers
        vec3 sum = vec3(0.0), basis = basisA.xyz;
        for (int c = 0; c < 9 * loopOne; c += 3)
        {
            sum += texelFetch(u_APVSHTex, ivec2(c, probe), 0).rgb * basis.x + texelFetch(u_APVSHTex, ivec2(c + 1, probe), 0).rgb * basis.y
                 + texelFetch(u_APVSHTex, ivec2(c + 2, probe), 0).rgb * basis.z;
            basis = c == 0 ? vec3(basisA.w, basisB.xy) : vec3(basisB.zw, basisC);
        }
        r += sum * w;
        total += w;
    }
    if (total <= 0.0)
        return vec3(0.0);
    found = true;
    r /= total;
    return max(r, vec3(0.0));
#endif
}

// ---------------------------------------------------------------- Fog

// The fog's share at this point (0: no fog, 1: full fog)
float CQ_FogAmount(vec3 worldPos)
{
    return CQ_FogAmountFrom(worldPos, CQ_CameraPosition());   // FrameData.glsl
}

vec3 CQ_ApplyFog(vec3 color, vec3 worldPos)
{
#ifdef CQ_SIMPLE_FRAME
    return color;
#endif
    if (CQ_Frame.FogColor.a < 0.5)
        return color;
    return mix(color, CQ_Frame.FogColor.rgb, CQ_FogAmount(worldPos));
}

// ---------------------------------------------------------------- Area lights
// Diffuse: the polygon's exact Lambert form factor (the edge integral); reflection: the "representative point" nearest
// to the reflected ray + Karis (2013) energy normalisation (the lobe is widened by the light's angular size).

float CQ_EdgeIntegral(vec3 a, vec3 b, vec3 n)
{
    float c = clamp(dot(a, b), -0.9999, 0.9999);
    vec3 cr = cross(a, b);
    float len = length(cr);
    if (len < 1e-6)
        return 0.0;
    return acos(c) * dot(cr / len, n);
}

vec3 CQ_AreaLightContribution(CQ_Surface s, CQ_AreaLight al, vec3 V, vec3 F0, vec3 energyCompensation)
{
    vec3 C = al.PositionRange.xyz;
    vec3 X = al.Right.xyz;
    vec3 Y = al.Up.xyz;
    float hx = length(X), hy = length(Y);
    if (hx < 1e-5 || hy < 1e-5)
        return vec3(0.0);
    vec3 Xn = X / hx, Yn = Y / hy;
    vec3 Nl = normalize(cross(Xn, Yn));
    vec3 toP = s.Position - C;
    float side = dot(toP, Nl);
    bool twoSided = al.ColorIntensity.w > 0.5;
    if (side <= 0.0 && !twoSided)
        return vec3(0.0);
    float dist = length(toP);
    if (dist >= al.PositionRange.w)
        return vec3(0.0);
    float window = CQ_RangeWindow(dist, al.PositionRange.w);
    bool disc = al.Right.w > 0.5;

    // Diffuse: the edge integral with the vertex directions (disc: an 8-sided polygon)
    vec3 N = s.Normal;
    float ff = 0.0;
    if (disc)
    {
        vec3 prev = normalize(C + X - s.Position);
        for (int k = 1; k <= 8; ++k)
        {
            float t = float(k) * 0.78539816;
            vec3 cur = normalize(C + X * cos(t) + Y * sin(t) - s.Position);
            ff += CQ_EdgeIntegral(prev, cur, N);
            prev = cur;
        }
    }
    else
    {
        vec3 v0 = normalize(C - X - Y - s.Position);
        vec3 v1 = normalize(C + X - Y - s.Position);
        vec3 v2 = normalize(C + X + Y - s.Position);
        vec3 v3 = normalize(C - X + Y - s.Position);
        ff = CQ_EdgeIntegral(v0, v1, N) + CQ_EdgeIntegral(v1, v2, N) + CQ_EdgeIntegral(v2, v3, N) + CQ_EdgeIntegral(v3, v0, N);
    }
    // The vertices counter-clockwise seen from +Z: the total is negative for a receiver on the
    // front side
    ff = (side > 0.0 ? -ff : ff) * (0.5 * INV_PI);
    ff = max(ff, 0.0);
    vec3 radiance = al.ColorIntensity.rgb * window;

    float NdotV = max(dot(N, V), 1e-4);
    vec3 Fd = CQ_F_SchlickRoughness(NdotV, F0, s.Roughness);
    vec3 kD = (1.0 - Fd) * (1.0 - s.Metallic);
    vec3 diffuse = kD * s.Albedo * radiance * ff;

    // Reflection: the point where the reflected ray crosses the light's plane, clipped to the shape. If the ray does not
    // go toward the plane (parallel or moving away), the place on the plane angularly nearest to the ray, the place the
    // intersection goes to as the ray becomes parallel: far from the foot point along the ray's in-plane component
    // (clipping gives the shape's edge); the two cases join seamlessly. The foot point used to be taken: it jumped, and
    // on the line where the reflected ray is parallel to the light's plane a sharp light / dark border walking with the
    // camera came up on the floor (the ArchViz garden light: 0.34 m beside the camera, 10-15 levels; on that side the
    // reflection was 10-30 times the real integral)
    vec3 R = reflect(-V, N);
    float denom = dot(R, Nl);
    float t = abs(denom) > 1e-6 ? -side / denom : -1.0;
    vec3 P = s.Position - Nl * side + (R - Nl * denom) * (t > 0.0 ? min(t, 1e4) : 1e4);
    vec3 local = P - C;
    float u = dot(local, Xn), v = dot(local, Yn);
    if (disc)
    {
        vec2 uv = vec2(u / hx, v / hy);
        float l = length(uv);
        if (l > 1.0) uv /= l;
        u = uv.x * hx;
        v = uv.y * hy;
    }
    else
    {
        u = clamp(u, -hx, hx);
        v = clamp(v, -hy, hy);
    }
    vec3 Pc = C + Xn * u + Yn * v;
    vec3 toL = Pc - s.Position;
    float dL = max(length(toL), 1e-4);
    vec3 L = toL / dL;
    float NdotL = dot(N, L);
    vec3 specular = vec3(0.0);
    if (NdotL > 0.0)
    {
        float area = disc ? 3.14159265 * hx * hy : 4.0 * hx * hy;
        float cosL = twoSided ? abs(dot(-L, Nl)) : max(dot(-L, Nl), 0.0);
        float solidAngle = min(area * cosL / (dL * dL), 6.2831853);
        float a = max(s.Roughness * s.Roughness, 0.002);
        float sourceRadius = sqrt(area * INV_PI);
        float aWide = Saturate(a + sourceRadius / (2.0 * dL));
        vec3 H = normalize(V + L);
        float NdotH = Saturate(dot(N, H));
        float VdotH = Saturate(dot(V, H));
        float D = CQ_D_GGX(NdotH, aWide);
        float Vis = CQ_V_SmithGGXCorrelated(NdotV, NdotL, a);
        vec3 F = CQ_F_Schlick(VdotH, F0);
        specular = D * Vis * F * energyCompensation * radiance * NdotL * solidAngle;
    }
    return diffuse + specular;
}

// ---------------------------------------------------------------- Main function

// The sun shadow of the last shaded surface (the G-buffer shadow attachment / TAA shadow change)
float g_CQSunShadow = 1.0;
// 290: the surface's indirect (ambient / IBL / light probe / lightmap) lighting, after the fog. Screen-space AO is applied only to
// this (as in Unreal and HDRP): AO used to darken the whole colour, the sun's direct light included; a blurry halo stayed on the
// sunny floor around a target board lying on the ground
vec3 g_CQIndirect = vec3(0.0);

// Light Profile: linear between 8 samples (t: 0..1)
float CQ_LightProfile(vec4 p0, vec4 p1, float t)
{
    float x = clamp(t, 0.0, 1.0) * 7.0;
    // The two samples beside x by their distance to it, the others 0 (an array indexed with x: slow registers on Direct3D, see the APV above)
    return dot(p0, max(1.0 - abs(x - vec4(0.0, 1.0, 2.0, 3.0)), vec4(0.0))) + dot(p1, max(1.0 - abs(x - vec4(4.0, 5.0, 6.0, 7.0)), vec4(0.0)));
}


vec4 CQ_ShadeSurface(CQ_Surface s)
{
    vec3 V = normalize(CQ_CameraPosition() - s.Position);
    float NdotV = max(dot(s.Normal, V), 1e-4);
    float roughness = clamp(s.Roughness, 0.045, 1.0);
    s.Roughness = roughness;

    // The sun's shadow first: its reads need many registers, and nothing of the shading below has to be kept during them.
    // A surface turned away from the sun gets no direct light (skin and hair let some through): its up to 32 shadow map reads are skipped, it
    // lies in its own shade
    vec2 pixel = gl_FragCoord.xy;
    bool sunLit = false;
    vec3 sunL = vec3(0.0, 1.0, 0.0);
    if (CQ_Frame.SunDirection.w > 0.5)
    {
        sunL = normalize(-CQ_Frame.SunDirection.xyz);
        sunLit = dot(s.Normal, sunL) > 0.0 || s.ShadingModel == 1 || s.ShadingModel == 2;
        g_CQSunShadow = sunLit ? CQ_SunShadow(s.Position, s.GeometricNormal, sunL, pixel) : 0.0;
    }

    vec3 F0 = mix(vec3(0.04), s.Albedo, s.Metallic);
    vec2 envBRDF = texture(u_BRDFLUT, vec2(NdotV, roughness)).rg;
    // Multiple scattering energy compensation (rough metals do not darken)
    vec3 energyCompensation = 1.0 + F0 * (1.0 / max(envBRDF.x + envBRDF.y, 1e-3) - 1.0);

    vec3 Lo = vec3(0.0);

    // Sun
    if (sunLit)
    {
        vec3 direct = CQ_EvaluateBRDF(s, V, sunL, CQ_Frame.SunColor.rgb, F0, energyCompensation);
        Lo += direct * mix(CQ_Frame.ShadowColor.rgb, vec3(1.0), g_CQSunShadow);
    }

    // Point lights
    int pointCount = CQ_POINT_LIGHT_COUNT;
    for (int i = 0; i < pointCount; ++i)
    {
        CQ_PointLight pl = CQ_Lights.PointLights[i];
        vec3 toLight = pl.PositionRange.xyz - s.Position;
        float dist = length(toLight);
        if (dist >= pl.PositionRange.w)
            continue;
        vec3 L = toLight / max(dist, 1e-4);
        float att = CQ_Attenuation(dist, pl.PositionRange.w, pl.Attenuation.xyz);
        att *= CQ_LightProfile(pl.Profile0, pl.Profile1, acos(clamp(-L.y, -1.0, 1.0)) / 3.14159265);
        Lo += CQ_EvaluateBRDF(s, V, L, pl.ColorIntensity.rgb * att, F0, energyCompensation);
    }

    // Spot lights
    int spotCount = CQ_SPOT_LIGHT_COUNT;
    for (int i = 0; i < spotCount; ++i)
    {
        CQ_SpotLight sl = CQ_Lights.SpotLights[i];
        vec3 toLight = sl.PositionRange.xyz - s.Position;
        float dist = length(toLight);
        if (dist >= sl.PositionRange.w)
            continue;
        vec3 L = toLight / max(dist, 1e-4);
        float cosTheta = dot(-L, normalize(sl.DirectionCosOuter.xyz));
        float cone = smoothstep(sl.DirectionCosOuter.w, sl.AttenuationCosInner.w, cosTheta);
        if (cone <= 0.0)
            continue;
        float att = CQ_Attenuation(dist, sl.PositionRange.w, sl.AttenuationCosInner.xyz) * cone;
        att *= CQ_LightProfile(sl.Profile0, sl.Profile1, acos(clamp(cosTheta, -1.0, 1.0)) / max(acos(clamp(sl.DirectionCosOuter.w, -1.0, 1.0)), 1e-3));
        Lo += CQ_EvaluateBRDF(s, V, L, sl.ColorIntensity.rgb * att, F0, energyCompensation);
    }

    // Area lights
    int areaCount = CQ_AREA_LIGHT_COUNT;
    for (int i = 0; i < areaCount; ++i)
        Lo += CQ_AreaLightContribution(s, CQ_Lights.AreaLights[i], V, F0, energyCompensation);

    // Indirect light
    // As in Unity: a static object from the lightmap; the others from the light probes (the probes carry the indirect light including the
    // sky and replace the ambient light), from the sky / ambient colour if there are no probes
    vec3 irradiance;
    bool probeFound = false;
    if (CQ_LIGHTMAP_ON)
        irradiance = texture(u_Lightmap, s.LightmapUV).rgb;
    else
    {
        irradiance = CQ_APVIrradiance(s.Position, s.Normal, probeFound);
        if (!probeFound)
            irradiance = CQ_AmbientDiffuse(s.Normal);
        // Ray Traced GI (Lumen-like): the ray-traced probe volume replaces the ambient light (sky visibility, colour bleeding,
        // emissive surfaces, multiple bounces); a soft transition to the old ambient light outside / at the edge of the volume.
        // A baked lightmap is kept
        if (CQ_TRACED_GI_ON)
        {
            float giCoverage, skyVisibility;
            vec3 gi = CQ_GIIrradianceVis(s.Position, s.Normal, V, giCoverage, skyVisibility);
            if (giCoverage > 0.0)
            {
                vec3 giLight = gi * CQ_Frame.GIVolume2.z;
                gi = giLight + CQ_AmbientDiffuse(s.Normal) * CQ_Frame.GIVolume2.w;
                irradiance = mix(irradiance, gi, giCoverage);
                // The sky reflection too only by the share that sees the sky (at least as much as Skylight Leaking); the remaining
                // share is the surroundings' GI light
                float vis = max(skyVisibility, CQ_Frame.GIVolume2.w);
                g_CQSkySpecularVisibility = mix(1.0, vis, giCoverage);
                g_CQGISpecularFill = giLight * (1.0 - vis) * giCoverage;
            }
        }
    }

    vec3 R = reflect(-V, s.Normal);
    // As roughness increases the reflection shifts toward the normal (Frostbite)
    R = mix(R, s.Normal, roughness * roughness);
    vec3 prefiltered = CQ_SpecularEnvironment(R, roughness, s.Position);
#if !defined(CQ_TEXTURE_BUDGET_16) && !defined(CQ_PLAIN_SURFACE)
    if (u_PlanarParams.x > 0.5)
    {
        float planeDist = abs(dot(u_PlanarPlane.xyz, s.Position) + u_PlanarPlane.w);
        float facing = dot(s.Normal, u_PlanarPlane.xyz);
        if (planeDist < u_PlanarParams.y && facing > 0.6 && roughness < u_PlanarParams.w)
        {
            vec2 uv = gl_FragCoord.xy * CQ_Frame.ScreenSize.zw + (s.Normal.xz - u_PlanarPlane.xz * facing) * u_PlanarParams.z;
            vec3 planar = texture(u_PlanarReflection, clamp(uv, vec2(0.001), vec2(0.999))).rgb;
            float w = (1.0 - planeDist / u_PlanarParams.y) * smoothstep(0.6, 0.9, facing) * (1.0 - roughness / u_PlanarParams.w);
            prefiltered = mix(prefiltered, planar, clamp(w, 0.0, 1.0));
        }
    }
#endif
    // Computed here, after the probe loops: a value kept during them costs a register of the shader's peak
    vec3 F = CQ_F_SchlickRoughness(NdotV, F0, roughness);
    vec3 kD = (1.0 - F) * (1.0 - s.Metallic);
    vec3 specularIndirect = prefiltered * (F0 * envBRDF.x + envBRDF.y) * energyCompensation;

    float specOcclusion = Saturate(pow(NdotV + s.AO, exp2(-16.0 * roughness - 1.0)) - 1.0 + s.AO);
    vec3 indirect = kD * irradiance * s.Albedo * s.AO + specularIndirect * specOcclusion;

    vec3 color = Lo + indirect + s.Emission;
    g_CQIndirect = indirect * (1.0 - CQ_FogAmount(s.Position));
    color = CQ_ApplyFog(color, s.Position);
    return vec4(color, s.Alpha);
}

// Post.HDR off: exposure, tone mapping and sRGB are applied here. The short programs know which of the two they are for (CQ_DISPLAY_OUTPUT)
vec4 CQ_FinalizeOutput(vec4 c, float toe)
{
#if defined(CQ_PLAIN_SURFACE) && !defined(CQ_DISPLAY_OUTPUT)
    return c;
#else
#ifndef CQ_DISPLAY_OUTPUT
    if (CQ_Frame.FeatureFlags.x == 1)
        return c;
#endif
    return vec4(CQ_ToDisplay(c.rgb, toe), c.a);
#endif
}

vec4 CQ_FinalizeOutput(vec4 c)
{
    return CQ_FinalizeOutput(c, 1.0);
}
