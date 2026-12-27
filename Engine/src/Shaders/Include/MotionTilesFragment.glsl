#include "Include/SceneDepth.glsl"
#include "Include/GatherCompat.glsl"

layout(location = 0) out vec4 Tile;
uniform sampler2D u_Depth;
uniform sampler2D u_Velocity;
uniform int u_HasVelocity = 0;
#ifdef CQ_MOTION_MASK
uniform sampler2D u_Mask;    // MovingShadowMask.cqsh: r a moving shadow volume, g what particles, water and moving transparent objects cover, b an opaque object moving this frame
#else
uniform sampler2D u_Reactive;   // r: the same cover
uniform vec4 u_ShadowBoxes[64]; // as in FSR2Hold.cqsh: the world boxes of moving shadow casters ([2i] min, [2i+1] max)
uniform int u_ShadowBoxCount = 0;
uniform vec3 u_TowardSun = vec3(0.0, 1.0, 0.0);
uniform mat4 u_InvViewProj;
#endif
uniform int u_HasReactive = 0;
uniform sampler2D u_Tiles;   // the first step's result
uniform int u_Spread = 0;    // 0: the first step (r an object velocity or a mark in the 4x4 pixels, g / b their smallest / largest depth, a the mask set or the largest coverage), 1: the second one
uniform float u_Near = 0.1;
uniform float u_Far = 1000.0;

float LinearDepth(float d)
{
    float z = d * 2.0 - 1.0;
    return 2.0 * u_Near * u_Far / max(u_Far + u_Near - z * (u_Far - u_Near), 1e-6);
}

#ifndef CQ_MOTION_MASK
// Can a surface point of the tile or of the four pixels around it lie in one of the shadow volumes: the world box around that part of the view between its nearest and farthest depth, its
// centre against the volumes' boxes grown by its half size (as TAARegionsFragment.glsl). Never no where FSR2Hold's own points would say yes
float ShadowReach(ivec2 t, float nearest, float farthest)
{
    if (u_ShadowBoxCount == 0 || nearest >= 1.0)   // (the sky receives no shadow)
        return 0.0;
    vec2 texel = 1.0 / vec2(textureSize(u_Depth, 0));
    vec3 lo = vec3(1e30), hi = vec3(-1e30);
    for (int k = 0; k < 8; ++k)
    {
        vec2 corner = (vec2(t * 4) + vec2((k & 1) == 0 ? -4.0 : 8.0, (k & 2) == 0 ? -4.0 : 8.0)) * texel;
        vec4 w = u_InvViewProj * vec4(corner * 2.0 - 1.0, ((k & 4) == 0 ? nearest : farthest) * 2.0 - 1.0, 1.0);
        lo = min(lo, w.xyz / w.w);
        hi = max(hi, w.xyz / w.w);
    }
    vec3 c = 0.5 * (lo + hi);
    vec3 e = 0.5 * (hi - lo) * 1.01 + vec3(0.01);
    vec3 dir = u_TowardSun;
    dir = mix(dir, vec3(1e-6), lessThan(abs(dir), vec3(1e-6)));
    vec3 inv = 1.0 / dir;
    for (int i = 0; i < u_ShadowBoxCount; ++i)
    {
        vec3 t1 = (u_ShadowBoxes[2 * i].xyz - e - c) * inv;
        vec3 t2 = (u_ShadowBoxes[2 * i + 1].xyz + e - c) * inv;
        vec3 tn = min(t1, t2), tf = max(t1, t2);
        if (min(min(tf.x, tf.y), tf.z) >= max(max(tn.x, tn.y), max(tn.z, 0.0)))
            return 1.0;
    }
    return 0.0;
}
#endif

void main()
{
    ivec2 t = ivec2(gl_FragCoord.xy);
    if (u_Spread == 1)
    {
        // The tile and its eight neighbours: at least the three pixels around it
        ivec2 last = textureSize(u_Tiles, 0) - 1;
        vec4 m = vec4(0.0, 1.0, 0.0, 0.0);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                vec4 n = texelFetch(u_Tiles, clamp(t + ivec2(x, y), ivec2(0), last), 0);
                m = vec4(max(m.r, n.r), min(m.g, n.g), max(m.ba, n.ba));
            }
        float edge = LinearDepth(m.b) > LinearDepth(m.g) * 1.0799 + 0.0199 ? 1.0 : 0.0;
#ifdef CQ_MOTION_MASK
        Tile = vec4(max(m.r, 0.25 * m.a), edge, 1.0, 1.0);
#else
        Tile = vec4(m.r, edge, ShadowReach(t, m.g, m.b), m.a > 0.14 ? 1.0 : 0.0);
#endif
        return;
    }
    vec2 texel = 1.0 / vec2(textureSize(u_Depth, 0));
    vec4 lo = vec4(1.0), hi = vec4(0.0), nearest = vec4(1e9), mark = vec4(0.0);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x)
        {
            vec2 corner = vec2(t * 4 + ivec2(x, y) * 2 + 1) * texel;   // the corner between 2x2 pixels
            vec4 d = CQ_SCENE_DEPTH(textureGather(u_Depth, corner, 0));
            lo = min(lo, d);
            hi = max(hi, d);
            if (u_HasVelocity == 1)
            {
                nearest = min(nearest, textureGather(u_Velocity, corner, 0));
                mark = max(mark, textureGather(u_Velocity, corner, 3));
            }
        }
    float masked = 0.0;
#ifdef CQ_MOTION_MASK
    vec4 most = vec4(0.0);
    for (int k = 0; k < 4; ++k)
    {
        vec2 corner = vec2(t * 4 + ivec2(k & 1, k >> 1) * 2 + 1) * texel;
        most = max(most, max(textureGather(u_Mask, corner, 0), textureGather(u_Mask, corner, 2)));
        if (u_HasReactive == 1)
            most = max(most, vec4(greaterThan(textureGather(u_Mask, corner, 1), vec4(0.003))));
    }
    masked = any(greaterThan(most, vec4(0.5))) ? 1.0 : 0.0;
#else
    if (u_HasReactive == 1)
    {
        vec4 most = vec4(0.0);
        for (int k = 0; k < 4; ++k)
            most = max(most, textureGather(u_Reactive, vec2(t * 4 + ivec2(k & 1, k >> 1) * 2 + 1) * texel, 0));
        masked = max(max(most.x, most.y), max(most.z, most.w));
    }
#endif
    bool object = u_HasVelocity == 1 && (any(lessThan(nearest, vec4(5000.0))) || any(greaterThan(mark, vec4(1.5))));
    Tile = vec4(object ? 1.0 : 0.0, min(min(lo.x, lo.y), min(lo.z, lo.w)), max(max(hi.x, hi.y), max(hi.z, hi.w)), masked);
}
