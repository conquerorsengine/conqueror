#include "Include/SceneDepth.glsl"
#include "Include/ControlFlow.glsl"
#include "Include/GatherCompat.glsl"
// TAARegions.cqsh (the camera still) and TAAMoveRegions.cqsh (CQ_TAA_MOVING 1): the fragment stage
layout(location = 0) out vec4 Region;   // r: 1 drawn by the whole program (0.5: a short one, moving camera), g: a moving object is in reach (a motion flag or an offset may be stored here)
                                        // b: water or a moving transparent object in reach (TAAMoveReactive.cqsh, TAAStillReactive.cqsh; 0.5: in a region that
                                        // is plain otherwise, TAAMovePlainReactive.cqsh), a: only the AR camera picture (0.4: perhaps some of it)
uniform vec2 u_Texel;             // 1 / the image's size (every texture here has that size)
uniform mat4 u_InvViewProj;       // jittered (drawn this frame), as in TAA
uniform sampler2D u_Depth;
uniform sampler2D u_GNormal;      // w >= 3.5: an opaque object moving this frame
uniform sampler2D u_Velocity;     // w: 0 where no object was drawn, 1 .. 3 on one
uniform sampler2D u_CoverageHistory;   // g > 0.5: a stored sub-pixel offset
uniform sampler2D u_Reactive;     // r > 0.003: a pixel covered by water or a moving transparent object (TAA: reactiveNow, over 3x3 pixels)
uniform int u_HasReactive = 0;
uniform int u_SplitReactive = 0;  // 1: there is a short program for the plain ones of those regions
uniform int u_HasMotionFlag = 0;
uniform int u_HasVelocity = 0;
uniform int u_HasCoverageHistory = 0;
uniform vec4 u_Drawn[32];         // the rectangles (uv) of what was drawn into the velocity buffer
uniform int u_DrawnCount = -1;    // -1: not known, it is read everywhere
uniform sampler2D u_RegionsBefore;   // the previous frame's regions
uniform int u_Chained = 0;        // 1: that frame wrote stored offsets only in its marked regions
uniform vec4 u_MovingRects[32];
uniform int u_MovingCount = 0;
uniform vec4 u_ShadowBoxes[64];
uniform int u_ShadowBoxCount = 0;
uniform vec4 u_ShadowGroups[12];
uniform int u_ShadowGroupCount = 0;
uniform vec3 u_TowardSun = vec3(0.0, 1.0, 0.0);
// 1, set by the C++ side: not known at compile time, so the loops are not unrolled
uniform int u_LoopOne = 1;
uniform float u_AOReach = 1.2;
uniform int u_HasPicture = 0;     // 1: the AR camera picture is the background
uniform sampler2D u_Scene;        // a: what the transparent surfaces leave of it (camera still; TAAMoveCells.cqsh looks at it while it moves)
uniform sampler2D u_RegionDepth;  // the nearest depth of the region and the pixels around it (DepthTiles.cqsh)
uniform int u_HasRegionDepth = 0;
#ifdef CQ_TAA_MOVING
uniform mat4 u_PrevViewProj;      // the previous frame's unjittered matrix
uniform float u_SlideLimit = 0.0;   // as in TAA
uniform sampler2D u_Cells;        // what every 4x4 pixels of this frame's depth and of the history hold (TAAMoveCells.cqsh)
uniform vec2 u_ImageSize;

float ViewW(float depth) { return 1.0 / max(abs(u_InvViewProj[2][3] * (depth * 2.0 - 1.0) + u_InvViewProj[3][3]), 1e-8); }   // (does not depend on the place)

// The largest / smallest of a channel over the region's 4x4 cells
#define CQ_CELL(x, y, comp) textureGather(u_Cells, (cell + vec2(x, y)) * texel, comp)
float LargestCell(vec4 a, vec4 b, vec4 c, vec4 d)
{
    a = max(max(a, b), max(c, d));
    return max(max(a.x, a.y), max(a.z, a.w));
}
#endif

// The largest value of a channel in the region and the pixel around it: 9x9 gathers over the texels -1 .. 16, a row of nine at a time (one by one every
// gather waited for the one before: 0.42 ms on the RX 580; all 81 at once took 256 registers: 0.27 ms)
#define CQ_AT(i, comp) textureGather(s, (first + vec2(2.0 * float(i), 2.0 * float(j))) * u_Texel, comp)
#define CQ_ROW(comp) max(max(max(CQ_AT(0, comp), CQ_AT(1, comp)), max(CQ_AT(2, comp), CQ_AT(3, comp))), \
                         max(max(max(CQ_AT(4, comp), CQ_AT(5, comp)), max(CQ_AT(6, comp), CQ_AT(7, comp))), CQ_AT(8, comp)))
float LargestW(sampler2D s, vec2 first)
{
    vec4 m = vec4(-1e9);
    for (int j = 0; j < 9 * u_LoopOne; ++j)
        m = max(m, CQ_ROW(3));
    return max(max(m.x, m.y), max(m.z, m.w));
}

float LargestR(sampler2D s, vec2 first)
{
    vec4 m = vec4(-1e9);
    for (int j = 0; j < 9 * u_LoopOne; ++j)
        m = max(m, CQ_ROW(0));
    return max(max(m.x, m.y), max(m.z, m.w));
}

float LargestG(sampler2D s, vec2 first)
{
    vec4 m = vec4(-1e9);
    for (int j = 0; j < 9 * u_LoopOne; ++j)
        m = max(m, CQ_ROW(1));
    return max(max(m.x, m.y), max(m.z, m.w));
}

#ifndef CQ_TAA_MOVING
// The smallest value of the depth / of the picture's share there
float LeastDepth(vec2 first)
{
    vec4 m = vec4(1e9);
#define s u_Depth
#define CQ_DEPTH_AT(i) CQ_SCENE_DEPTH(CQ_AT(i, 0))
    for (int j = 0; j < 9 * u_LoopOne; ++j)
        m = min(m, min(min(min(CQ_DEPTH_AT(0), CQ_DEPTH_AT(1)), min(CQ_DEPTH_AT(2), CQ_DEPTH_AT(3))),
                       min(min(min(CQ_DEPTH_AT(4), CQ_DEPTH_AT(5)), min(CQ_DEPTH_AT(6), CQ_DEPTH_AT(7))), CQ_DEPTH_AT(8))));
#undef CQ_DEPTH_AT
#undef s
    return min(min(m.x, m.y), min(m.z, m.w));
}

float LeastShare(vec2 first)
{
    vec4 m = vec4(1e9);
#define s u_Scene
    for (int j = 0; j < 9 * u_LoopOne; ++j)
        m = min(m, min(min(min(CQ_AT(0, 3), CQ_AT(1, 3)), min(CQ_AT(2, 3), CQ_AT(3, 3))),
                       min(min(min(CQ_AT(4, 3), CQ_AT(5, 3)), min(CQ_AT(6, 3), CQ_AT(7, 3))), CQ_AT(8, 3))));
#undef s
    return min(min(m.x, m.y), min(m.z, m.w));
}
#endif

bool RayHitsBox(vec3 p, vec3 inv, vec3 lo, vec3 hi)
{
    vec3 t1 = (lo - p) * inv;
    vec3 t2 = (hi - p) * inv;
    vec3 tn = min(t1, t2), tf = max(t1, t2);
    return min(min(tf.x, tf.y), tf.z) >= max(max(tn.x, tn.y), max(tn.z, 0.0));
}

// Can a point of the region's world box (centre c, half size e) lie in the box's shadow volume or within the occlusion's reach of it: the centre
// against the box grown by the half size
bool Reaches(vec3 c, vec3 e, vec3 inv, vec3 lo, vec3 hi)
{
    vec3 near = e + vec3(u_AOReach);
    return RayHitsBox(c, inv, lo - e, hi + e) || (all(greaterThanEqual(c, lo - near)) && all(lessThanEqual(c, hi + near)));
}

// A gather of depths with the sky's (1) as 0
vec4 Solid(vec4 d) { return mix(d, vec4(0.0), greaterThanEqual(d, vec4(1.0))); }
#define CQ_DEPTH(i) CQ_SCENE_DEPTH(textureGather(u_Depth, (first + vec2(2.0 * float(i), 2.0 * float(j))) * u_Texel, 0))
#ifdef CQ_TAA_MOVING
#define CQ_REACHES(r) (r)
// 0 no, 1 within reach, 2 in the shadow of an object that only slid (its history slides too: the whole program)
int ShadowReaches(vec2 lowPixel, float nearest, float farthest)
{
#else
#define CQ_REACHES(r) false
bool ShadowReaches(vec2 lowPixel)
{
    // The surfaces' depth range in the region (the sky receives no shadow)
    vec4 nearest4 = vec4(1.0), farthest4 = vec4(0.0);
    vec2 first = lowPixel + 1.0;
    for (int j = 0; j < 8 * u_LoopOne; ++j)
    {
        vec4 a = CQ_DEPTH(0), b = CQ_DEPTH(1), c = CQ_DEPTH(2), d = CQ_DEPTH(3), e = CQ_DEPTH(4), f = CQ_DEPTH(5), g = CQ_DEPTH(6), h = CQ_DEPTH(7);
        nearest4 = min(nearest4, min(min(min(a, b), min(c, d)), min(min(e, f), min(g, h))));
        farthest4 = max(farthest4, max(max(max(Solid(a), Solid(b)), max(Solid(c), Solid(d))), max(max(Solid(e), Solid(f)), max(Solid(g), Solid(h)))));
    }
    float nearest = min(min(nearest4.x, nearest4.y), min(nearest4.z, nearest4.w));
    float farthest = max(max(farthest4.x, farthest4.y), max(farthest4.z, farthest4.w));
#endif
    if (nearest >= 1.0)
        return CQ_REACHES(0);
    // The world box around that part of the view (its eight corners; a pixel wider on every side)
    vec3 lo = vec3(1e30), hi = vec3(-1e30);
    for (int k = 0; k < 8 * u_LoopOne; ++k)
    {
        vec2 corner = (lowPixel + vec2((k & 1) == 0 ? -1.0 : 17.0, (k & 2) == 0 ? -1.0 : 17.0)) * u_Texel;
        vec4 w = u_InvViewProj * vec4(corner * 2.0 - 1.0, ((k & 4) == 0 ? nearest : farthest) * 2.0 - 1.0, 1.0);
        lo = min(lo, w.xyz / w.w);
        hi = max(hi, w.xyz / w.w);
    }
    vec3 c = 0.5 * (lo + hi);
    vec3 e = 0.5 * (hi - lo) * 1.01 + vec3(0.01);
    vec3 dir = u_TowardSun;
    dir = mix(dir, vec3(1e-6), lessThan(abs(dir), vec3(1e-6)));
    vec3 inv = 1.0 / dir;
    int reach = 0;
    for (int g = 0; g < u_ShadowGroupCount; ++g)
    {
        vec4 groupLo = u_ShadowGroups[2 * g], groupHi = u_ShadowGroups[2 * g + 1];
        if (!Reaches(c, e, inv, groupLo.xyz, groupHi.xyz))
            continue;
        for (int i = int(groupLo.w); i < int(groupHi.w); ++i)
            if (Reaches(c, e, inv, u_ShadowBoxes[2 * i].xyz, u_ShadowBoxes[2 * i + 1].xyz))
            {
#ifdef CQ_TAA_MOVING
                // (the unknown slide is a huge one)
                if (RayHitsBox(c, inv, u_ShadowBoxes[2 * i].xyz - e, u_ShadowBoxes[2 * i + 1].xyz + e)
                    && length(vec2(u_ShadowBoxes[2 * i].w, u_ShadowBoxes[2 * i + 1].w)) < 1.01 * u_SlideLimit * ViewW(farthest))
                    return 2;
                reach = 1;
#else
                return true;
#endif
            }
    }
    return CQ_REACHES(reach);
}

#ifdef CQ_TAA_MOVING
// Can every pixel of the region be drawn by TAAMovePlain.cqsh (ResolvePlain in Include/TAAFragment.glsl)? Apart from moving objects (main) that asks for: only
// surfaces within two pixels, without a deep step in any 3x3 (edge: false), or only sky; the history's place inside the image, and there no motion flag, no
// stored offset and, for the sky, no surface. A hair stricter than the pixels ask: a region may be left to the whole program without need, never the other
// way round
bool Plain(vec2 lowPixel, float nearest, float farthest, bool edge, out bool marksNear)
{
    marksNear = true;   // (as long as it is not known better)
    bool sky = nearest >= 1.0;
    // Where the region's pixels were in the previous frame: the box around that part of the view, a little deeper (a pixel continues its surface's slope)
    float deeper = 2.0 * (farthest - nearest);
    float from = sky ? 1.0 : max(nearest - deeper, 0.0), to = sky || edge ? 1.0 : min(farthest + deeper, 0.9999999);
    vec2 lo = vec2(1e9), hi = vec2(-1e9);
    float leastW = 1e9;
    for (int k = 0; k < 8 * u_LoopOne; ++k)
    {
        vec2 corner = (lowPixel + vec2((k & 1) == 0 ? -2.0 : 18.0, (k & 2) == 0 ? -2.0 : 18.0)) * u_Texel;
        vec4 w = u_InvViewProj * vec4(corner * 2.0 - 1.0, ((k & 4) == 0 ? from : to) * 2.0 - 1.0, 1.0);
        vec4 p = u_PrevViewProj * (w / w.w);
        leastW = min(leastW, p.w);
        vec2 at = p.xy / p.w * 0.5 + 0.5;
        lo = min(lo, at);
        hi = max(hi, at);
    }
    lo = floor(lo * u_ImageSize) - 2.0;
    hi = floor(hi * u_ImageSize) + 2.0;
    // (a region right in front of the camera may have been spread over much of the image)
    if (leastW <= 0.0 || any(lessThan(lo, vec2(0.0))) || any(greaterThanEqual(hi, u_ImageSize)) || any(greaterThan(hi - lo, vec2(63.0))))
        return false;
    // The history's cells there: 1 not the clean sky's, 2 a motion flag, 3 a stored offset
    vec2 texel = 1.0 / vec2(textureSize(u_Cells, 0));
    lo = floor(lo * 0.25);
    hi = floor(hi * 0.25);
    vec4 state = vec4(0.0);
    for (float y = lo.y + 1.0; y <= hi.y + 1.0; y += 2.0)
        for (float x = lo.x + 1.0; x <= hi.x + 1.0; x += 4.0)
            state = max(state, max(textureGather(u_Cells, vec2(x, y) * texel, 3), textureGather(u_Cells, vec2(min(x + 2.0, hi.x + 1.0), y) * texel, 3)));
    float most = max(max(state.x, state.y), max(state.z, state.w));
    marksNear = most > 2.5;
    return !edge && most < (sky ? 0.5 : 1.5) && (sky || farthest < 0.9999);
}
#endif

void main()
{
    vec2 lowPixel = floor(gl_FragCoord.xy) * 16.0;
    float somePicture = u_HasPicture == 1 ? 0.4 : 0.0;
    bool reactive = u_HasReactive == 1 && LargestR(u_Reactive, lowPixel) > 0.0029;
    if (reactive && u_SplitReactive == 0)
    {
        Region = vec4(1.0, 1.0, 1.0, somePicture);
        return;
    }
    bool reached = false;
    // The rectangles of moving transparent objects, with TAA's three pixels around them and one more
    vec2 lowUV = (lowPixel - 4.0) * u_Texel, highUV = (lowPixel + 20.0) * u_Texel;
    for (int i = 0; i < u_MovingCount && !reached; ++i)
        reached = all(greaterThanEqual(highUV, u_MovingRects[i].xy)) && all(lessThanEqual(lowUV, u_MovingRects[i].zw));
    // Two pixels around the region: the 3x3 of its edge pixels, one more for the rounding
    lowUV = (lowPixel - 2.0) * u_Texel;
    highUV = (lowPixel + 18.0) * u_Texel;
    bool drawn = u_DrawnCount < 0;
    for (int i = 0; i < u_DrawnCount && !drawn; ++i)
        drawn = all(greaterThanEqual(highUV, u_Drawn[i].xy)) && all(lessThanEqual(lowUV, u_Drawn[i].zw));
    if (!reached && u_HasVelocity == 1 && drawn)
        reached = LargestW(u_Velocity, lowPixel) > 0.5;
    if (!reached && u_HasMotionFlag == 1)
        reached = LargestW(u_GNormal, lowPixel) >= 3.5;
#ifndef CQ_TAA_MOVING   // (a moving camera's history lies elsewhere: Plain)
    if (!reached && u_HasCoverageHistory == 1)
    {
        // An offset within a pixel of this region lies in it or in one of its neighbours
        bool possible = u_Chained == 0;
        ivec2 last = textureSize(u_RegionsBefore, 0) - 1;
        for (int k = 0; k < 9 * u_LoopOne && !possible; ++k)
            possible = texelFetch(u_RegionsBefore, clamp(ivec2(gl_FragCoord.xy) + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), last), 0).g > 0.5;
        if (possible)
            reached = LargestG(u_CoverageHistory, lowPixel) > 0.5;
    }
#endif
#ifdef CQ_TAA_MOVING
    // The depths of the region and two pixels around it; an edge: against the sky or something much farther
    vec2 cell = floor(gl_FragCoord.xy) * 4.0, texel = 1.0 / vec2(textureSize(u_Cells, 0));
    vec4 r0 = CQ_CELL(1.0, 1.0, 0), r1 = CQ_CELL(3.0, 1.0, 0), r2 = CQ_CELL(1.0, 3.0, 0), r3 = CQ_CELL(3.0, 3.0, 0);
    float farthest = LargestCell(CQ_CELL(1.0, 1.0, 1), CQ_CELL(3.0, 1.0, 1), CQ_CELL(1.0, 3.0, 1), CQ_CELL(3.0, 3.0, 1));
    float nearest = -LargestCell(-r0, -r1, -r2, -r3);
    bool edge = LargestCell(CQ_CELL(1.0, 1.0, 2), CQ_CELL(3.0, 1.0, 2), CQ_CELL(1.0, 3.0, 2), CQ_CELL(3.0, 3.0, 2)) > 0.5
                || (nearest < 1.0 && LargestCell(r0, r1, r2, r3) >= 1.0);
    int reach = 0;
    if (!reached && u_ShadowBoxCount > 0)
        reach = ShadowReaches(lowPixel, nearest, farthest);
    bool marksNear = false;
    bool plain = !reached && reach < 2 && Plain(lowPixel, nearest, farthest, edge, marksNear);
    // Nothing but the AR camera picture, in the history too: TAAPicture.cqsh takes it as it is (a: 1)
    if (u_HasPicture == 1 && plain && !reactive && nearest >= 1.0
        && LargestCell(CQ_CELL(1.0, 1.0, 2), CQ_CELL(3.0, 1.0, 2), CQ_CELL(1.0, 3.0, 2), CQ_CELL(3.0, 3.0, 2)) < 0.2)
    {
        Region = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    // (a pixel of the sky beside a surface makes an edge)
    Region = vec4(plain ? 0.5 * float(reach) : 1.0, marksNear || (!plain && (reached || reach > 0)) ? 1.0 : 0.0, 0.0, edge || nearest >= 1.0 ? somePicture : 0.0);
    // Something transparent moves over it: a pixel without a usable history gets a motion flag there
    if (reactive)
        Region.rgb = vec3(1.0, 1.0, plain && reach == 0 ? 0.5 : 1.0);
#else
    if (!reached && u_ShadowBoxCount > 0)
        reached = ShadowReaches(lowPixel);
    Region = reached ? vec4(1.0, 1.0, 0.0, 0.0) : vec4(0.0);
    // Nothing but the AR camera picture, in the history too: TAAPicture.cqsh takes it as it is
    CQ_BRANCH if (u_HasPicture == 1 && !reached)
    {
        // (every look at all the region's pixels costs as much as a read over the whole image: only what is not known already)
        float nearest = u_HasRegionDepth == 1 ? texelFetch(u_RegionDepth, ivec2(gl_FragCoord.xy), 0).r : LeastDepth(lowPixel);
        bool picture = nearest >= 1.0;
        CQ_BRANCH if (picture)
        {
            // A few pixels first: a transparent surface mostly covers many of them
            ivec2 low = ivec2(lowPixel), last = textureSize(u_Scene, 0) - 1;
            float share = min(min(texelFetch(u_Scene, min(low + ivec2(3, 4), last), 0).a, texelFetch(u_Scene, min(low + ivec2(12, 3), last), 0).a),
                              min(texelFetch(u_Scene, min(low + ivec2(4, 12), last), 0).a, texelFetch(u_Scene, min(low + ivec2(11, 11), last), 0).a));
            picture = share >= 0.999;
            CQ_BRANCH if (picture)
                picture = LeastShare(lowPixel) >= 0.999;
        }
        CQ_BRANCH if (picture)
        {
            // Regions that were nothing but the picture in the frame before left no share of a surface in the history
            bool clean = u_Chained == 1;
            ivec2 last = textureSize(u_RegionsBefore, 0) - 1;
            for (int k = 0; k < 9 * u_LoopOne && clean; ++k)
                clean = texelFetch(u_RegionsBefore, clamp(ivec2(gl_FragCoord.xy) + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), last), 0).a > 0.5;
            CQ_BRANCH if (!clean)
                picture = LargestR(u_CoverageHistory, lowPixel) < 0.049;
        }
        Region.a = picture ? 1.0 : somePicture;
    }
#endif
}
