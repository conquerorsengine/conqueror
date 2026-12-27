#include "Include/SceneDepth.glsl"
// The shared declarations and functions of ExactFill.cqsh (while the camera moves) and ExactFillStill.cqsh
// (while still)
#ifndef CQ_EXACT_FILL_COMMON
#define CQ_EXACT_FILL_COMMON
in vec2 v_UV;

uniform sampler2D u_Current;         // the jittered frame at the internal resolution (LDR)
uniform sampler2D u_Depth;           // the depth at the internal resolution (jittered)
uniform sampler2D u_History;         // TAAU's previous output (at the output resolution)
uniform sampler2D u_ExactRange;      // this frame's exact depth: the nearest / farthest distance per pixel (1e30 sky)
uniform sampler2D u_ExactPrevRange;  // the previous frame's
uniform int u_HasExactPrev = 0;
uniform sampler2D u_FarHistPrev;     // 352: the previous frame's far-surface colour history
uniform int u_HasFarHistPrev = 0;
uniform sampler2D u_ExactWide;       // the nearest / farthest of u_ExactRange over 5x5 output pixels (u_Still)
uniform sampler2D u_ExactShare;      // the share of the samples falling on the nearest surface (u_Still)
uniform mat4 u_InvViewProj;          // the jittered inverse view-projection (internal depth)
uniform mat4 u_InvViewProjNow;       // the unjittered inverse view-projection
uniform mat4 u_PrevViewProj;         // the previous frame's unjittered view-projection
uniform vec2 u_ProjZ;                // distance = y / (z_ndc + x)
uniform vec2 u_InTexel;
uniform vec2 u_OutTexel;
uniform vec2 u_JitterUV;

float ViewW(vec2 uv, float depth)
{
    vec4 w = u_InvViewProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return 1.0 / max(abs(w.w), 1e-8);
}

// Is the internal sample on the surface at distance dist; other: the pixel's other (near) surface, the sample counts as that one if it is
// closer to it (352: the two-surface threshold 2 %, tolerance 3 %; the same as TAAU's surface groups)
bool OnSurface(ivec2 t, float dist, bool sky, float other)
{
    float dep = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r);
    float w = ViewW((vec2(t) + 0.5) * u_InTexel, dep);
    bool on = abs(w - dist) < 0.03 * dist + 0.02 && !(other < 1e29 && abs(w - other) < abs(w - dist));
    return sky ? dep >= 1.0 : (dep < 1.0 && on);
}

// (All loops here read their texels side by side and weigh them afterwards, without a branch around a read: one after the other, a pixel at a silhouette made the 63 around it wait
// for as many trips to the memory.)
// The far surface's colour from the outer ring of the 5x5, otherwise from the history at the
// surface's previous place (a 1: found)
vec4 FarColor(float dN, float dF, bool fSky, vec2 inPos, ivec2 base, ivec2 inMax)
{
    vec3 sum = vec3(0.0);
    float wsum = 0.0;
    for (int k = 0; k < 8; ++k)
    {
        ivec2 o = k < 4 ? ivec2((k & 1) * 4 - 2, (k >> 1) * 4 - 2) : ((k & 1) == 0 ? ivec2((k & 2) - 1, 0) * 2 : ivec2(0, (k & 2) - 1) * 2);
        ivec2 t = clamp(base + o, ivec2(0), inMax);
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        float w = OnSurface(t, dF, fSky, dN) ? exp(-0.7 * dot(d, d)) : 0.0;
        sum += max(texelFetch(u_Current, t, 0).rgb, vec3(0.0)) * w;
        wsum += w;
    }
    if (wsum > 0.0)
    {
        return vec4(sum / wsum, 1.0);
    }
    if (u_HasExactPrev == 0)
        return vec4(0.0);
    // The surface's previous place
    float zNdc = fSky ? 0.999999 : u_ProjZ.y / dF - u_ProjZ.x;
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (pc.w <= 0.0 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return vec4(0.0);
    ivec2 psz = textureSize(u_ExactPrevRange, 0);
    vec2 pp = puv * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float best = 1e9;
    ivec2 bestTexel = p0;   // its colour is read once, at the end
    for (int k = 0; k < 4; ++k)
    {
        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
        bool single = rr.x > 1e29 || rr.y <= rr.x * 1.02 + 0.02;
        bool match = fSky ? rr.x > 1e29 : (single && abs(rr.x - pc.w) < 0.03 * pc.w + 0.02);
        float dq = length(vec2(q) - pp);
        if (match && dq < best)
        {
            best = dq;
            bestTexel = q;
        }
    }
    if (best > 1e8 && fSky)
        for (int k = 0; k < 7; ++k)
        {
            ivec2 q = clamp(p0 + ivec2(0, k - 3), ivec2(0), psz - 1);
            float dq = length(vec2(q) - pp);
            if (texelFetch(u_ExactPrevRange, q, 0).r > 1e29 && dq < best)
            {
                best = dq;
                bestTexel = q;
            }
        }
    return best < 1e8 ? vec4(max(texelFetch(u_History, bestTexel, 0).rgb, vec3(0.0)), 1.0) : vec4(0.0);
}

// 352: the far surface's kept colour from the previous frame: the previous place of the surface's point at this pixel, the history of the
// pixel there that has two surfaces and a far surface at the same distance (rgb, a age + 1; 0 none)
vec4 FarHistoryAt(float dF, bool fSky)
{
    if (u_HasFarHistPrev == 0 || u_HasExactPrev == 0)
        return vec4(0.0);
    float zNdc = fSky ? 0.999999 : u_ProjZ.y / dF - u_ProjZ.x;
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (pc.w <= 0.0 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return vec4(0.0);
    ivec2 psz = textureSize(u_ExactPrevRange, 0);
    vec2 pp = puv * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float best = 1e9;
    vec4 res = vec4(0.0);
    for (int k = 0; k < 4; ++k)
    {
        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
        bool mixedPrev = !(rr.x > 1e29 || rr.y <= rr.x * 1.02 + 0.02);
        bool match = mixedPrev && (fSky ? rr.y > 1e29 : (rr.y < 1e29 && abs(rr.y - pc.w) < 0.03 * pc.w + 0.02));
        vec4 h = texelFetch(u_FarHistPrev, q, 0);
        float dq = length(vec2(q) - pp);
        if (match && h.a > 0.5 && dq < best)
        {
            best = dq;
            res = h;
        }
    }
    return res;
}

// The colour of the far surface of a two-surface pixel (r: the nearest / farthest distance of the exact depth). Returns: if there is no
// sample of it in the 3x3, the colour from the ring, a single-surface history or the kept colour history (a 1); if there is a sample in the
// 3x3 or nothing was found, a 0 (TAAU uses its own group). farHist: this frame's value of the far-surface colour history (352)
vec4 FarSurfaceColor(vec2 r, out vec4 farHist)
{
    farHist = vec4(0.0);
    float dN = r.x, dF = r.y;
    bool fSky = dF > 1e29;
    vec2 inSize = 1.0 / u_InTexel;
    ivec2 inMax = ivec2(inSize) - 1;
    vec2 inPos = (v_UV + u_JitterUV) * inSize - 0.5;
    ivec2 base = ivec2(floor(inPos + 0.5));
    vec3 s = vec3(0.0);
    float ws = 0.0;
    for (int k = 0; k < 9; ++k)
    {
        ivec2 t = clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax);
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        float w = OnSurface(t, dF, fSky, dN) ? exp(-2.7 * dot(d, d)) : 0.0;
        s += max(texelFetch(u_Current, t, 0).rgb, vec3(0.0)) * w;
        ws += w;
    }
    vec4 prevFar = FarHistoryAt(dF, fSky);
    if (ws > 0.0)
    {
        // Sampled in the 3x3 (TAAU uses its own group): the kept colour half and half with the previous kept colour (the noise of a single
        // jittered sample)
        vec3 cf = s / ws;
        farHist = vec4(prevFar.a > 0.5 ? mix(prevFar.rgb, cf, 0.5) : cf, 1.0);
        return vec4(0.0);
    }
    vec4 f = FarColor(dN, dF, fSky, inPos, base, inMax);
    if (f.a > 0.5)
    {
        farHist = vec4(f.rgb, 1.0);
        return f;
    }
    if (prevFar.a > 0.5 && prevFar.a < 60.0)
    {
        farHist = vec4(prevFar.rgb, prevFar.a + 1.0);
        return vec4(prevFar.rgb, 1.0);
    }
    return vec4(0.0);
}
#endif
