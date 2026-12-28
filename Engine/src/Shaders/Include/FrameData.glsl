// Conqueror's Engine - per-frame constants (UBO, binding 0) and the light list (UBO, binding 1)
// C++ counterpart: Renderer/Utilities/Renderer3D/RendererUBO.h  (the layout must be EXACTLY the same)

#define CQ_MAX_CASCADES 4
#define CQ_MAX_POINT_LIGHTS 64
#define CQ_MAX_SPOT_LIGHTS 32
#define CQ_MAX_AREA_LIGHTS 16

layout(std140, binding = 0) uniform CQ_FrameBlock
{
    mat4 View;
    mat4 Projection;
    mat4 ViewProjection;
    mat4 InvView;
    mat4 InvProjection;
    vec4 CameraPosTime;          // xyz camera, w time (s)
    vec4 ScreenSize;             // w, h, 1/w, 1/h

    // Ambient light
    vec4 AmbientSkyColor;        // rgb, a = intensity
    vec4 AmbientEquatorColor;
    vec4 AmbientGroundColor;
    ivec4 AmbientParams;         // x source (0 skybox,1 colour,2 gradient), y IBL present, z point light count, w spot count
    vec4 IrradianceSH[9];        // IBL diffuse SH (divided by π, directly * albedo)
    vec4 IBLParams;              // x reflection intensity, y prefilter max mip, z cos(rot), w sin(rot)

    // Fog
    vec4 FogColor;               // rgb, a = on
    vec4 FogParams;              // x mode, y density, z start, w end
    vec4 FogParams2;             // x height falloff, y base height; Post.HDR off (FeatureFlags.x 0): z exposure, w tone mapper (Tonemap.glsl)

    // Directional light (sun)
    vec4 SunDirection;           // xyz the direction the light travels, w on
    vec4 SunColor;               // rgb * intensity

    // Shadows
    vec4 ShadowParams;           // x on, y strength, z quality (0 hard,1 soft,2 very soft), w softness
    vec4 ShadowParams2;          // x depth bias, y normal bias, z cascade count, w blend band
    vec4 ShadowColor;
    mat4 LightSpace[CQ_MAX_CASCADES];
    vec4 CascadeSplits;          // view distance
    vec4 CascadeTexelWorld;
    vec4 CascadeRects[CQ_MAX_CASCADES]; // atlas: xy offset, zw scale

    ivec4 FeatureFlags;          // x HDR output, y lightmap, z APV, w reflection probe count
    ivec4 DebugParams;           // x view mode (editor), y area light count
    vec4 RenderParams;           // x material texture mip bias (upscaling: when the internal resolution is low, textures from the mip at the output resolution),
                                 // y our TAAU's / SGSR 2's extra bias (CQ_MaterialLodBias), z 1: nearer textures take it too (our TAAU),
                                 // w 1: in motion too, TAAU makes the pixels of the raw samples of the last frames (0..1, less in a fast turn)

    // the Ray Traced GI probe volume (Include/DynamicGI.glsl)
    vec4 GIVolume0;              // xyz the smallest cell, w probe spacing (m; 0 = off)
    vec4 GIVolume1;              // xyz probe count, w atlas layer column
    vec4 GIVolume2;              // x normal offset, y view offset (ratio of the spacing), z intensity, w sky leak

    vec4 CameraMotion;           // xyz the eye's movement since the previous frame (world), w the image centre's shift by turning (pixels)
} CQ_Frame;

// Liste 1 item 7: how many pixels a still surface at this world position slides on screen this frame because the camera moved or turned (the
// part of the eye's movement across the line of sight). A field of view change alone counts as zero
float CQ_CameraSlidePx(vec3 worldPos)
{
    vec3 r = worldPos - CQ_Frame.CameraPosTime.xyz;
    float d2 = max(dot(r, r), 1e-6);
    vec3 across = CQ_Frame.CameraMotion.xyz - r * (dot(CQ_Frame.CameraMotion.xyz, r) / d2);
    return CQ_Frame.CameraMotion.w + length(across) / sqrt(d2) * 0.5 * CQ_Frame.ScreenSize.y * CQ_Frame.Projection[1][1];
}

struct CQ_PointLight
{
    vec4 PositionRange;          // xyz, w range
    vec4 ColorIntensity;         // rgb * intensity
    vec4 Attenuation;            // x constant, y linear, z quadratic
    vec4 Profile0, Profile1;     // Light Profile: 8 samples by angle (default 1)
};

struct CQ_SpotLight
{
    vec4 PositionRange;
    vec4 ColorIntensity;
    vec4 DirectionCosOuter;      // xyz direction, w cos(outer angle)
    vec4 AttenuationCosInner;    // x constant, y linear, z quadratic, w cos(inner angle)
    vec4 Profile0, Profile1;     // Light Profile: 8 samples from the axis to the outer angle (default 1)
};

// A rectangle / disc area light (emits toward +Z = right x up)
struct CQ_AreaLight
{
    vec4 PositionRange;
    vec4 ColorIntensity;         // w: two-sided
    vec4 Right;                  // xyz half width, w shape (0 rectangle, 1 disc)
    vec4 Up;                     // xyz half height
};

layout(std140, binding = 1) uniform CQ_LightBlock
{
    CQ_PointLight PointLights[CQ_MAX_POINT_LIGHTS];
    CQ_SpotLight SpotLights[CQ_MAX_SPOT_LIGHTS];
    CQ_AreaLight AreaLights[CQ_MAX_AREA_LIGHTS];
} CQ_Lights;

vec3 CQ_CameraPosition() { return CQ_Frame.CameraPosTime.xyz; }

// Distance fog amount at a world point seen from a camera position (0: no fog, 1: only fog); Lighting.glsl CQ_FogAmount uses this frame's
// camera, the temporal filters also the previous camera's position (367: the fog of a surface changes while the camera moves)
float CQ_FogAmountFrom(vec3 worldPos, vec3 cameraPos)
{
    if (CQ_Frame.FogColor.a < 0.5)
        return 0.0;
    float dist = length(worldPos - cameraPos);
    int mode = int(CQ_Frame.FogParams.x + 0.5);
    float density = CQ_Frame.FogParams.y;
    float f;
    if (mode == 0)
        f = clamp((dist - CQ_Frame.FogParams.z) / max(CQ_Frame.FogParams.w - CQ_Frame.FogParams.z, 1e-3), 0.0, 1.0);
    else if (mode == 1)
        f = 1.0 - exp(-density * dist);
    else
        f = 1.0 - exp(-(density * dist) * (density * dist));
    float heightFalloff = CQ_Frame.FogParams2.x;
    if (heightFalloff > 0.0)
        f *= exp(-heightFalloff * max(worldPos.y - CQ_Frame.FogParams2.y, 0.0));
    return clamp(f, 0.0, 1.0);
}
float CQ_Time() { return CQ_Frame.CameraPosTime.w; }
