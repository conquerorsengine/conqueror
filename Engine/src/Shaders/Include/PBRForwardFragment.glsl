// Conqueror's Engine - the PBR forward fragment body (shared by PBR.cqsh and PBRSkinned.cqsh). The
// Shader Graph injection markers are here; MaterialCompiler replaces them after expanding the
// includes.

#include "Include/Common.glsl"
#include "Include/FrameData.glsl"
#include "Include/BiasedTexture.glsl"
#include "Include/Lighting.glsl"

layout(location = 0) out vec4 FragColor;
#ifndef CQ_DISPLAY_OUTPUT   // Post.HDR off: the scene's target has only the colour
// For SSR: xy octahedral world normal, z roughness, w 2 + metallic (an opaque surface; on an object moving this
// frame 4 + metallic: the Temporal AA motion flag). Transparents write 0: since the source alpha is 0 in the
// blend, the data of the opaque surface below is kept.
layout(location = 1) out vec4 CQ_GBufferNormal;
// 3: the sun shadow (TAA: a surface whose shadow changes, e.g. the shadow of a moving object, does
// not trust the history)
layout(location = 3) out float CQ_GBufferShadow;
uniform float u_MotionFlag = 0.0;   // 2: moved this frame (Renderer3D)
// For SSGI: linear albedo (rgb) + ambient occlusion (a); transparents 0 (the opaque below is kept)
layout(location = 2) out vec4 CQ_GBufferAlbedo;
// 290: indirect lighting (rgb, linear HDR, after the fog): the screen-space AO is applied only to this; transparents 0 (the opaque
// below is kept), unlit / debug view 0 (no AO applied)
layout(location = 4) out vec4 CQ_GBufferIndirect;
#endif

vec2 CQ_OctEncode(vec3 n)
{
    n /= max(abs(n.x) + abs(n.y) + abs(n.z), 1e-5);
    if (n.z < 0.0)
        n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return n.xy;
}

in VS_OUT {
    vec3 FragPos;
    vec3 Normal;
#ifndef CQ_PLAIN_NO_MAPS
    vec3 Tangent;
#endif
    vec2 TexCoord;
#ifndef CQ_PLAIN_NO_MAPS
    vec2 TexCoord2;
    mat3 TBN;
#endif
    vec4 Color;
} fs_in;

struct Material {
    vec3 Albedo;
    float Metallic;
    float Roughness;
    float AO;
    vec3 EmissionColor;
    float EmissionStrength;
    vec2 Tiling;
    vec2 Offset;
    // So std140 gives the same offsets as the HLSL (D3D11/12) packing: vec3 on a 16-byte boundary, int
    // at the very end
    vec3 SubsurfaceColor;
    float SubsurfaceAmount;
    int ShadingModel;
};

uniform Material u_Material;
uniform sampler2D u_AlbedoMap;
uniform sampler2D u_NormalMap;
uniform sampler2D u_MetallicMap;
uniform sampler2D u_RoughnessMap;
uniform sampler2D u_AOMap;
uniform sampler2D u_EmissionMap;

uniform bool u_UseAlbedoMap;
// CQ_PLAIN_SURFACE / CQ_PLAIN_NO_MAPS: the short programs (PBRPlain.cqsh ...); what they leave out is known when the program is chosen
#ifdef CQ_PLAIN_NO_MAPS
const bool u_UseNormalMap = false, u_UseMetallicMap = false, u_UseRoughnessMap = false, u_UseAOMap = false, u_UseEmissionMap = false;
#else
uniform bool u_UseNormalMap;
uniform bool u_UseMetallicMap;
uniform bool u_UseRoughnessMap;
uniform bool u_UseAOMap;
uniform bool u_UseEmissionMap;
#endif

#if (defined(CQ_PLAIN_SURFACE) || defined(CQ_OPAQUE_SURFACE)) && !defined(CQ_SURFACE_ALPHA)
const int u_RenderMode = 0;
#else
uniform int u_RenderMode = 0;      // 0 opaque, 1 cutout, 2 transparent
#endif
#ifdef CQ_SIMPLE_FRAME   // chosen for materials with the mesh's own UVs
const int u_WorldAligned = 0;
#else
uniform int u_WorldAligned = 0;    // 1: UV from the world position (a three-axis projection), 2: in object space (metres); Tiling = repeats per metre
#endif
uniform float u_AlphaClip = 0.5;
uniform int u_MetallicChannel = 0;   // the glTF metallic/roughness texture: metallic B (2), roughness G (1)
uniform int u_RoughnessChannel = 0;
uniform bool u_MapsScaleFactors = false; // glTF: texture * factor (otherwise the texture replaces the factor)
uniform float u_Opacity = 1.0;
uniform vec3 u_Tint = vec3(1.0);         // the instance colour multiplier (Model.Tint), sRGB like the material colour
uniform mat4 u_Transform;

// Shader Graph compatibility
#define u_CameraPos CQ_CameraPosition()
#define u_Time CQ_Time()

// #GRAPH_INJECT_UNIFORMS#

// A code shader (Create > Shader > Lit Shader): if CQ_USER_SURFACE is defined before the include, the user changes the
// surface
#ifdef CQ_USER_SURFACE
void CQ_UserSurface(inout CQ_Surface surface, vec2 uv);
#endif

// 401: the material texture mip bias. RenderParams.x: the upscaler's bias (the mip of the output resolution; native TAA one finer);
// RenderParams.y: our TAAU's extra bias (PostProcessStack::GetCurrentTemporalDetailLodBias), used where a texture is seen face-on: always where it is
// strongly minified (mip level 4-5 and up: the target board at 8 m, whose thin dark frame the coarse mip blurred into the white rings), on nearer
// textures while the surface moves slowly on screen (Liste 1 item 7, below; the ceiling's grid lines under the bridge, mip 1-3, turned darker than
// SSAA with it until the spatial sharpener after TAAU was limited, Sharpen.cqsh). In motion a texture seen at a grazing angle (the ground / ramp grid
// lines) flickered more with it. The footprint's size and elongation: the singular values of the texel-space uv derivatives (textureQueryLod is not in GLSL ES)
float CQ_MaterialLodBias(vec2 uvRef)
{
#ifdef CQ_DISPLAY_OUTPUT   // no TAAU without HDR
    return CQ_Frame.RenderParams.x;
#else
    if (CQ_Frame.RenderParams.y == 0.0 || !u_UseAlbedoMap)
        return CQ_Frame.RenderParams.x;
    vec2 ts = vec2(textureSize(u_AlbedoMap, 0));
    vec2 dx = dFdx(uvRef) * ts, dy = dFdy(uvRef) * ts;
    float a = dot(dx, dx), b = dot(dx, dy), c = dot(dy, dy);
    float h = sqrt(max(0.25 * (a - c) * (a - c) + b * b, 0.0));
    float lmax = 0.5 * (a + c) + h, lmin = max(0.5 * (a + c) - h, 1e-20);
    float elong = sqrt(lmax / lmin);
    float lod = 0.5 * log2(max(lmax, 1e-20));
    // Liste 1 item 7: nearer textures take it too while the surface slides less than ~2 pixels a frame (the seams between the pyramid's cubes
    // while aiming: a dark texture border at mip 3-4, 0.87 -> 0.91 of SSAA's depth, their error 5.3 -> 3.4 levels). In fast motion most pixels are newly seen or their history
    // is clipped, nothing accumulates the finer texture: the thin lines of the walls missed more frames while jumping (jump_bridge_sliver)
    // Such a surface takes it at every angle: turned away from the camera as the pyramid's sides are, the gaps between its cubes had 0.86 of SSAA's depth while aiming, the seams 0.92
    // (now 0.88 and 0.96; test aim_gaps_dark_tnis)
    // (RenderParams.z: 1 with our TAAU, 0 with SGSR 2)
    // RenderParams.w 1: TAAU makes the pixels of the raw samples of the last frames, nothing is clipped, and the surfaces take it at every speed. Running up a ramp its lines kept 0.73 of
    // SSAA's depth without it, 0.85 with it, and they flickered less. Three quarters of a mip there: the plane through the samples (RawFrames.glsl) leaves less noise. Down to 0 in a fast turn: surfaces that are in view for a few frames only have too few samples for it
    // 2: the camera stands: the whole mip, SSAA's own level (every pixel gathers the samples of the jitter's cycle)
    float slow = CQ_Frame.RenderParams.z * max(1.0 - smoothstep(1.5, 3.0, CQ_CameraSlidePx(fs_in.FragPos)), min(CQ_Frame.RenderParams.w, 1.0));
    return CQ_Frame.RenderParams.x + CQ_Frame.RenderParams.y * (1.0 + 0.5 * CQ_Frame.RenderParams.w) * max(1.0 - smoothstep(1.5, 3.0, elong), slow) * max(smoothstep(4.0, 5.0, lod), slow);
#endif
}

void main()
{
    vec2 uv = fs_in.TexCoord * u_Material.Tiling + u_Material.Offset;
    vec4 albedoSample = vec4(1.0);
    float cqLodBias = CQ_MaterialLodBias(uv);
    if (u_WorldAligned != 0)
    {
        // Three-axis projection: the axes most perpendicular to the surface blend weighted; the other maps use
        // the dominant plane
        vec3 pos = fs_in.FragPos;
        vec3 nrm = normalize(fs_in.Normal);
        if (u_WorldAligned == 2)
        {
            // Object space (no rotation, scaled): the texture moves with the object, keeps its metre
            // size at any scale
            mat3 m = mat3(u_Transform);
            vec3 sc = vec3(length(m[0]), length(m[1]), length(m[2]));
            mat3 rot = mat3(m[0] / max(sc.x, 1e-6), m[1] / max(sc.y, 1e-6), m[2] / max(sc.z, 1e-6));
            pos = transpose(rot) * (fs_in.FragPos - vec3(u_Transform[3]));
            nrm = normalize(transpose(rot) * nrm);
        }
        vec3 wn = abs(nrm);
        vec3 w = pow(wn, vec3(8.0));
        w /= max(w.x + w.y + w.z, 1e-5);
        vec3 p = pos * vec3(u_Material.Tiling.x, u_Material.Tiling.y, u_Material.Tiling.x);
        vec2 uvX = p.zy + u_Material.Offset;
        vec2 uvY = p.xz + u_Material.Offset;
        vec2 uvZ = p.xy + u_Material.Offset;
        uv = (wn.x > wn.y && wn.x > wn.z) ? uvX : ((wn.y > wn.z) ? uvY : uvZ);
        cqLodBias = CQ_MaterialLodBias(uv);
        if (u_UseAlbedoMap)
            albedoSample = CQ_BiasedTexture(u_AlbedoMap, uvX, cqLodBias) * w.x + CQ_BiasedTexture(u_AlbedoMap, uvY, cqLodBias) * w.y + CQ_BiasedTexture(u_AlbedoMap, uvZ, cqLodBias) * w.z;
    }
    else if (u_UseAlbedoMap)
        albedoSample = CQ_BiasedTexture(u_AlbedoMap, uv, cqLodBias);
    float alpha = albedoSample.a * u_Opacity;
    if (u_RenderMode == 1 && alpha < u_AlphaClip)
        discard;

    // The Mesh Paint vertex colour multiplies the albedo (white on an unpainted object)
    vec3 albedo = SRGBToLinear(albedoSample.rgb * u_Material.Albedo * u_Tint * fs_in.Color.rgb);

    float metallic = u_UseMetallicMap ? CQ_BiasedTexture(u_MetallicMap, uv, cqLodBias)[u_MetallicChannel] * (u_MapsScaleFactors ? u_Material.Metallic : 1.0)
                                      : u_Material.Metallic;
    float roughness = u_UseRoughnessMap ? CQ_BiasedTexture(u_RoughnessMap, uv, cqLodBias)[u_RoughnessChannel] * (u_MapsScaleFactors ? u_Material.Roughness : 1.0)
                                        : u_Material.Roughness;
    float ao = u_UseAOMap ? CQ_BiasedTexture(u_AOMap, uv, cqLodBias).r * u_Material.AO : u_Material.AO;

    vec3 emission = u_UseEmissionMap ? SRGBToLinear(CQ_BiasedTexture(u_EmissionMap, uv, cqLodBias).rgb) * u_Material.EmissionColor
                                     : u_Material.EmissionColor;
    emission *= u_Material.EmissionStrength;

    vec3 geometricNormal = normalize(fs_in.Normal);
    if (!gl_FrontFacing)
        geometricNormal = -geometricNormal; // two-sided materials

    vec3 N;
    if (u_UseNormalMap)
    {
#ifndef CQ_PLAIN_NO_MAPS
        vec3 tangentNormal = CQ_BiasedTexture(u_NormalMap, uv, cqLodBias).xyz * 2.0 - 1.0;
        N = normalize(fs_in.TBN * tangentNormal);
        if (!gl_FrontFacing)
            N = -N;
#endif
    }
    else
    {
        N = geometricNormal;
    }

    // #GRAPH_INJECT_EVALUATION#

    CQ_Surface surface;
    surface.Position = fs_in.FragPos;
    surface.Normal = normalize(N);
    surface.GeometricNormal = geometricNormal;
    surface.Albedo = albedo;
    surface.Metallic = Saturate(metallic);
    surface.Roughness = Saturate(roughness);
    surface.AO = Saturate(ao);
    surface.Emission = emission;
    surface.Alpha = (u_RenderMode == 2) ? alpha : 1.0;
#ifdef CQ_PLAIN_SURFACE
    surface.LightmapUV = vec2(0.0);
#ifdef CQ_SURFACE_UNLIT
    surface.ShadingModel = 4;
#else
    surface.ShadingModel = 0;
#endif
    surface.Tangent = vec3(0.0);
#else
    surface.LightmapUV = fs_in.TexCoord2;
    surface.ShadingModel = u_Material.ShadingModel;
    surface.Tangent = fs_in.TBN[0];
#endif
    surface.SubsurfaceColor = u_Material.SubsurfaceColor;
    surface.SubsurfaceAmount = u_Material.SubsurfaceAmount;
#ifdef CQ_USER_SURFACE
    CQ_UserSurface(surface, uv);
#endif

    // Unlit: fully rough in the G-buffer so screen-space reflections / GI are not added to this
    // surface
    bool unlit = surface.ShadingModel == 4;
#ifndef CQ_DISPLAY_OUTPUT
    CQ_GBufferShadow = 1.0;   // the shading (below) writes the sun shadow; lit in the debug / unlit path
    CQ_GBufferIndirect = u_RenderMode == 2 ? vec4(0.0) : vec4(0.0, 0.0, 0.0, 1.0);
#endif

    // Editor debug views
#ifdef CQ_PLAIN_SURFACE
    const int debugView = 0;
#else
    int debugView = CQ_Frame.DebugParams.x;
#endif
    if (debugView == 1)
        FragColor = CQ_FinalizeOutput(vec4(surface.Albedo + surface.Emission, 1.0));
    else if (debugView == 2)
        FragColor = CQ_FinalizeOutput(vec4(SRGBToLinear(surface.Normal * 0.5 + 0.5), 1.0));
    else if (debugView == 4)
        FragColor = CQ_FinalizeOutput(vec4(SRGBToLinear(vec3(surface.Metallic, surface.Roughness, 0.0)), 1.0));
    else if (debugView == 5)
        FragColor = CQ_FinalizeOutput(vec4(SRGBToLinear(vec3(surface.AO)), 1.0));
    else if (debugView == 6 || debugView == 7)
        // 318: separate greyscale Metallic / Roughness (the raw value on screen: 0.75 roughness is
        // grey 191)
        FragColor = CQ_FinalizeOutput(vec4(SRGBToLinear(vec3(debugView == 6 ? surface.Metallic : surface.Roughness)), 1.0));
    else if (unlit && debugView == 0)
        FragColor = CQ_FinalizeOutput(vec4(surface.Albedo + surface.Emission, surface.Alpha), u_RenderMode == 2 ? 0.0 : 1.0);
    else
    {
        CQ_Surface shaded = surface;
        if (debugView == 3)
        {
            shaded.Albedo = vec3(0.75);
            shaded.Metallic = 0.0;
            shaded.Emission = vec3(0.0);
        }
        FragColor = CQ_FinalizeOutput(CQ_ShadeSurface(shaded), u_RenderMode == 2 ? 0.0 : 1.0);
#ifndef CQ_DISPLAY_OUTPUT
        CQ_GBufferShadow = g_CQSunShadow;
        if (u_RenderMode != 2)
            CQ_GBufferIndirect = vec4(g_CQIndirect, 1.0);
#endif
    }

#ifndef CQ_DISPLAY_OUTPUT
    // After the shading: before it, these eight values would take eight of the shader's registers at its peak (Lighting.glsl)
    CQ_GBufferNormal = u_RenderMode == 2 ? vec4(0.0) : vec4(CQ_OctEncode(surface.Normal), unlit ? 1.0 : surface.Roughness, 2.0 + u_MotionFlag + clamp(surface.Metallic, 0.0, 1.0));
    CQ_GBufferAlbedo = u_RenderMode == 2 ? vec4(0.0) : vec4(surface.Albedo * (1.0 - surface.Metallic), surface.AO);
#endif
}
