#include "Include/SceneDepth.glsl"
#include "Include/ControlFlow.glsl"

#include "Include/Common.glsl"
#include "Include/GatherCompat.glsl"

layout(location = 0) out vec4 FragColor;

in vec3 v_Near;
in vec3 v_Mid;

uniform mat4 u_ViewProjection;
uniform vec3 u_CameraPos;
#ifdef CQ_GRID_COMPOSITE
const int u_Plane = 0;
#else
uniform int u_Plane = 0;              // 0 XZ (3D ground), 1 XY (2D)
#endif
uniform float u_BaseSize = 1.0;       // the smallest base cell (m)
uniform float u_Opacity = 1.0;
uniform float u_FadeDistance = 0.0;   // 0 = automatic
uniform int u_LinearOutput = 1;
#ifdef CQ_GRID_COMPOSITE
const int u_Orthographic = 0;
#else
uniform int u_Orthographic = 0;
#endif
uniform vec3 u_MinorColor = vec3(0.86);
uniform vec3 u_MajorColor = vec3(1.0);
#ifdef CQ_GRID_COMPOSITE
const int u_Background = 0;
#else
uniform int u_Background = 0;         // 1: a background layer (2D view; everything in front of the grid)
#endif
uniform float u_DepthErrorQuad = 0.0;   // the distance error of the depth quantisation: d² · this (perspective)
uniform float u_DepthErrorConst = 0.0;  // orthographic: constant
// 1: the scene depth samples are not at the pixel centre (MSAA: a per-sample depth test or the depth resolved from sample 0)
uniform int u_SampleSpread = 0;
// CQ_GRID_COMPOSITE (GridComposite.cqsh): over the final image (after anti-aliasing and tone mapping, without going into TAA; EditorGrid::RenderDeferred). The depth
// test is done by hand from the scene depth, the blend in linear space with u_Below (a copy of the final image)
uniform mat4 u_InvViewProjection;       // unjittered (composite)
uniform sampler2D u_SceneDepth;         // the scene depth (drawn with this frame's jitter)
uniform sampler2D u_Below;              // the final image (sRGB)
uniform vec2 u_JitterNDC = vec2(0.0);   // the scene's subpixel jitter this frame
uniform vec2 u_OutputSize = vec2(1.0);
uniform sampler2D u_CoverageHistory;    // the accumulated coverage of the previous frame (on the grid plane)
uniform int u_CoverageHistoryValid = 0;
uniform mat4 u_PrevViewProjection;      // the previous frame's unjittered view-projection
uniform float u_CoverageFeedback = 0.9;
uniform int u_CoverageStill = 0;        // 1: the camera is still (the history is clipped only from above, a long accumulation)
uniform sampler2D u_ObjectVelocity;     // the object motion vectors (at the scene's internal resolution; w: 0 static, 1 a moving object,
uniform int u_HasObjectVelocity = 0;    // 2 an object's place in the previous frame, 3 a newly appearing sprite)
// 355: exact depth: this frame's opaque draws of the view without jitter, at u_ExactFactor times the output resolution
// (u_ExactFactor² samples per pixel, their positions known exactly; EditorGrid.cpp)
uniform int u_HasExact = 0;
uniform sampler2D u_ExactDepth;
uniform int u_ExactRadius = 2;          // the output pixels around a pixel whose samples are compared with the scene's depth (1.5 internal pixels, rounded up)
uniform int u_ExactFactor = 3;
uniform int u_LoopOne = 1;               // 1, set by the C++ side: not known at compile time, so the loop is not unrolled
uniform vec2 u_ExactJitter = vec2(0.0);  // the exact depth's offset this frame (output pixels; for accumulation while still): the image shifts by +offset
uniform vec2 u_ProjZ = vec2(-1.0, -0.2);  // the projection's (2,2), (3,2) elements: distance = (3,2) / (z_ndc + (2,2))
layout(location = 1) out vec2 CoverageOut;   // composite: this frame's accumulated coverage (this attachment is masked while drawing into the scene)

// An adaptation of Ben Golus' "pristine grid": anti-aliased, moiré-free lines of a CONSTANT pixel
// width. (A thickness proportional to the cell would make the lines metres thick at the upper LOD
// levels.)
// Is a line (or the average density of cells smaller than a pixel) within 1.5 pixels of this pixel: only there does the composite find how much of the
// grid the scene hides
bool g_NearLine = false;

// uv: the position in cells, deriv: its change per pixel in half cells, toPixels: 1 / (3 deriv); pixelWidth is at least 1
float GridLines(vec2 uv, vec2 deriv, vec2 toPixels, float pixelWidth)
{
    vec2 gridUV = 1.0 - abs(fract(uv) * 2.0 - 1.0); // 0 on the line
    vec2 target = min(deriv * pixelWidth, vec2(0.5));
    vec2 outer = max(target, deriv) + deriv * 1.5;   // the line's outer edge, a 3-pixel soft edge inwards
    if (any(lessThan(gridUV, outer + deriv * 1.5)) || any(greaterThan(deriv, vec2(0.5))))
        g_NearLine = true;
    vec2 g = clamp((outer - gridUV) * toPixels, vec2(0.0), vec2(1.0));
    g = g * g * (3.0 - 2.0 * g);
    g *= min(1.5 * toPixels, vec2(1.0));   // target / the drawn width
    // When the cells get smaller than a pixel, fall to the average density (no moiré)
    g = mix(g, target, clamp(deriv * 2.0 - 1.0, 0.0, 1.0));
    return mix(g.x, 1.0, g.y);
}

// The grid lies in a plane, and 1 / distance (along the view direction) of a plane is a linear function of the place on the screen: a sample's own point on
// the grid takes two multiply-adds instead of a ray of its own (the ends of the ray, their two divides, the direction's length). g_PullAlong: how much a metre
// along the pixel's ray changes that distance
uniform vec3 u_PlaneInvW = vec3(0.0);
float g_PullAlong = 1.0;

float PlaneInvW(vec2 ndc)
{
    return dot(u_PlaneInvW, vec3(ndc, 1.0));
}

// Is the grid in front of the scene there (1), given its 1 / distance (iw; not above 0: beyond the horizon) and moved toward the camera by the pull
vec4 GridShown(vec4 iw, float pull, vec4 sceneDepth)
{
    vec4 pulled = iw / (1.0 - pull * g_PullAlong * iw);
    vec4 gridDepth = (u_ProjZ.y * pulled - u_ProjZ.x) * 0.5 + 0.5;
    vec4 shown = step(gridDepth, sceneDepth) * vec4(greaterThan(iw, vec4(0.0)));
    return max(shown, vec4(greaterThanEqual(sceneDepth, vec4(1.0))));   // (1.0: sky)
}

// Composite: the share of the grid that stays in front of the scene's objects in this pixel (0..1). The scene was drawn with jitter this
// frame: the sample c in the scene texture shows the unjittered (c - jitter) position; the pixel's unjittered position falls at uv + jitter
// in the texture. Each of the 4 samples around it is tested, as when it used to be drawn into the scene, with the depth where its own ray
// meets the ground plane (with the same pull-forward margin) and summed with bilinear weights: soft at an object's edge, it does not wiggle
// with the jitter; on a surface coplanar with the ground the grid shows as before
float SceneCoverageAt(vec2 fragCoord, float pull)
{
    ivec2 sz = textureSize(u_SceneDepth, 0);
    vec2 uv = fragCoord / u_OutputSize;
    vec2 p = (uv + u_JitterNDC * 0.5) * vec2(sz) - 0.5;
    ivec2 b = ivec2(floor(p));
    vec2 f = p - vec2(b);
    float cover = 0.0;
    for (int k = 0; k < 4; ++k)
    {
        ivec2 o = ivec2(k & 1, k >> 1);
        ivec2 t = clamp(b + o, ivec2(0), sz - 1);
        float w = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);
        float sceneDepth = CQ_SCENE_DEPTH(texelFetch(u_SceneDepth, t, 0).r);
        vec2 ndc = (vec2(t) + 0.5) / vec2(sz) * 2.0 - 1.0 - u_JitterNDC;
        cover += w * GridShown(vec4(PlaneInvW(ndc)), pull, vec4(sceneDepth)).x;
    }
    return cover;
}

float LinearDistance(float depth)
{
    return depth >= 1.0 ? 1e30 : u_ProjZ.y / (depth * 2.0 - 1.0 + u_ProjZ.x);
}

// 355: coverage from the exact depth: every sample of the pixel cuts the ground plane with its own ray, and the grid point (with
// the same pull-forward margin) is visible if it is in front of that sample's depth. No accumulation: identical frame to frame
// while the camera is still, this frame itself while moving. range: the nearest / farthest distance of the pixel's samples (1e30: sky)
// The usual nine samples are read with four gathers (they overlap in the middle)
float ExactCoverage(ivec2 ip, float pull, out vec2 range)
{
    vec2 perSample = 2.0 / (float(u_ExactFactor) * u_OutputSize);
    // The first sample's place, in NDC
    vec2 ndc = (vec2(ip) + 0.5 / float(u_ExactFactor) - u_ExactJitter) / u_OutputSize * 2.0 - 1.0;
    float iw = PlaneInvW(ndc);
    vec2 slope = u_PlaneInvW.xy * perSample;
    float cover = 0.0, nearest = 1.0, farthest = 0.0;
    ivec2 first = ip * u_ExactFactor;
    CQ_BRANCH if (u_ExactFactor == 3)
    {
        vec2 texel = 1.0 / vec2(textureSize(u_ExactDepth, 0)), at = vec2(first) + 1.0;
        // Each gather's own samples (own: not in one before) are added at once: few values are kept, so that Intel's compiler can run 16 pixels together
#define CQ_SAMPLES(across, up, own) { vec4 depths = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (at + vec2(across, up)) * texel, 0)); \
        cover += dot(GridShown(iw + slope.x * (across + vec4(0.0, 1.0, 1.0, 0.0)) + slope.y * (up + vec4(1.0, 1.0, 0.0, 0.0)), pull, depths), own); \
        nearest = min(nearest, min(min(depths.x, depths.y), min(depths.z, depths.w))); farthest = max(farthest, max(max(depths.x, depths.y), max(depths.z, depths.w))); }
        CQ_SAMPLES(0.0, 0.0, vec4(1.0))
        CQ_SAMPLES(1.0, 0.0, vec4(0.0, 1.0, 1.0, 0.0))
        CQ_SAMPLES(0.0, 1.0, vec4(1.0, 1.0, 0.0, 0.0))
        CQ_SAMPLES(1.0, 1.0, vec4(0.0, 1.0, 0.0, 0.0))
    }
    else
        for (int s = 0; s < u_ExactFactor * u_ExactFactor; ++s)
        {
            ivec2 sub = ivec2(s % u_ExactFactor, s / u_ExactFactor);
            float sceneDepth = CQ_SCENE_DEPTH(texelFetch(u_ExactDepth, first + sub, 0).r);
            cover += GridShown(vec4(iw + dot(slope, vec2(sub))), pull, vec4(sceneDepth)).x;
            nearest = min(nearest, sceneDepth);
            farthest = max(farthest, sceneDepth);
        }
    range = vec2(LinearDistance(nearest), LinearDistance(farthest));
    return cover / float(u_ExactFactor * u_ExactFactor);
}

vec2 ExactAccumulate(float c)
{
    if (u_CoverageStill == 0 || u_CoverageHistoryValid == 0)
        return vec2(c, 1.0);
    vec2 px = gl_FragCoord.xy;
    if (u_HasObjectVelocity == 1)
    {
        ivec2 vsz = textureSize(u_ObjectVelocity, 0);
        ivec2 vc = clamp(ivec2(px / u_OutputSize * vec2(vsz)), ivec2(0), vsz - 1);
        for (int k = 0; k < 9; ++k)
            if (texelFetch(u_ObjectVelocity, clamp(vc + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), vsz - 1), 0).w > 0.5)
                return vec2(c, 1.0);
    }
    ivec2 hsz = textureSize(u_CoverageHistory, 0);
    vec2 hist = texelFetch(u_CoverageHistory, clamp(ivec2(px), ivec2(0), hsz - 1), 0).rg;
    if (hist.y < 0.5)
        return vec2(c, 1.0);   // no line was here in the previous frame
    float n = max(hist.y - floor(hist.y / 64.0 + 1e-3) * 64.0, 1.0);
    // The offset changes it by at most one subsample cell: if it is very different the scene has changed (the
    // history is dropped)
    if (abs(hist.x - c) > 0.5)
        return vec2(c, 1.0);
    return vec2(mix(c, hist.x, min(n / (n + 1.0), 0.94)), min(n + 1.0, 63.0));
}

// While the camera moves: a gap between two cubes is thinner than a pixel, and which of the pixel's 3 x 3 samples fall into it changes in every frame. With this frame's samples
// alone the axis line behind it was there in one frame and gone in the next. The share is accumulated here too, and it moves with the surface that hides the grid: the nearest one in
// the pixel and right around it (its own place in the previous frame), so nothing open is carried onto a cube. Where nothing hides the grid it is not touched
vec2 ExactFollow(float c, vec2 own, vec3 dir, float pull)
{
    if (u_CoverageHistoryValid == 0)
        return vec2(c, 1.0);
    // The two nearest columns / rows of samples in the pixels beside, below and above (a gather between four samples each)
    vec2 texel = 1.0 / vec2(textureSize(u_ExactDepth, 0)), first = floor(gl_FragCoord.xy) * float(u_ExactFactor);
    vec4 left = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (first + vec2(-1.0, 1.0)) * texel, 0)), right = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (first + vec2(4.0, 1.0)) * texel, 0));
    vec4 below = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (first + vec2(1.0, -1.0)) * texel, 0)), above = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (first + vec2(1.0, 4.0)) * texel, 0));
    vec4 around = min(min(left, right), min(below, above));
    float nearest = min(own.x, LinearDistance(min(min(around.x, around.y), min(around.z, around.w))));
    if (nearest > 1e29 || (c > 0.999 && nearest > own.y * 0.97 - 0.01))
        return vec2(c, 1.0);
    vec2 px = gl_FragCoord.xy;
    if (u_HasObjectVelocity == 1)
    {
        ivec2 vsz = textureSize(u_ObjectVelocity, 0);
        ivec2 vc = clamp(ivec2(px / u_OutputSize * vec2(vsz)), ivec2(0), vsz - 1);
        for (int k = 0; k < 9; ++k)
            if (texelFetch(u_ObjectVelocity, clamp(vc + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), vsz - 1), 0).w > 0.5)
                return vec2(c, 1.0);
    }
    // That surface's point in this pixel, and where it was
    vec4 toW = vec4(u_ViewProjection[0][3], u_ViewProjection[1][3], u_ViewProjection[2][3], u_ViewProjection[3][3]);
    vec3 world = v_Near + dir * ((nearest - dot(toW, vec4(v_Near, 1.0))) / dot(toW.xyz, dir));
    vec4 prev = u_PrevViewProjection * vec4(world, 1.0);
    if (prev.w <= 0.0)
        return vec2(c, 1.0);
    ivec2 hsz = textureSize(u_CoverageHistory, 0);
    vec2 p = (prev.xy / prev.w * 0.5 + 0.5) * vec2(hsz) - 0.5;
    if (any(lessThan(p, vec2(-0.5))) || any(greaterThan(p, vec2(hsz) - 0.5)))
        return vec2(c, 1.0);
    // Only the pixels that had a line near them hold a share (count 0: none). The four around the place; if all of them hold one, sixteen with sharp weights (Catmull-Rom, kept within
    // the four): averaged between the pixels anew in every frame, the line spread a pixel onto the cubes' faces
    ivec2 b = ivec2(floor(p));
    vec2 f = p - vec2(b);
    float sum = 0.0, weight = 0.0, n = 0.0, lo = 1.0, hi = 0.0;
    bool all4 = true;
    for (int k = 0; k < 4; ++k)
    {
        ivec2 o = ivec2(k & 1, k >> 1);
        vec2 h = texelFetch(u_CoverageHistory, clamp(b + o, ivec2(0), hsz - 1), 0).rg;
        bool held = h.y > 0.5;
        float w = !held ? 0.0 : (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);
        all4 = all4 && held;
        lo = min(lo, h.x);
        hi = max(hi, h.x);
        sum += w * h.x;
        weight += w;
        n = max(n, w > 0.0 ? h.y - floor(h.y / 64.0 + 1e-3) * 64.0 : 0.0);
    }
    if (weight < 0.05)
        return vec2(c, 1.0);
    CQ_BRANCH if (all4 && hi > lo)
    {
        vec4 wx = vec4(f.x * (-0.5 + f.x * (1.0 - 0.5 * f.x)), 1.0 + f.x * f.x * (-2.5 + 1.5 * f.x), f.x * (0.5 + f.x * (2.0 - 1.5 * f.x)), f.x * f.x * (-0.5 + 0.5 * f.x));
        vec4 wy = vec4(f.y * (-0.5 + f.y * (1.0 - 0.5 * f.y)), 1.0 + f.y * f.y * (-2.5 + 1.5 * f.y), f.y * (0.5 + f.y * (2.0 - 1.5 * f.y)), f.y * f.y * (-0.5 + 0.5 * f.y));
        sum = 0.0;
        weight = 0.0;
        CQ_LOOP for (int k = 0; k < 16; ++k)
        {
            ivec2 o = ivec2(k & 3, k >> 2);
            vec2 h = texelFetch(u_CoverageHistory, clamp(b + o - 1, ivec2(0), hsz - 1), 0).rg;
            float w = h.y < 0.5 ? 0.0 : wx[o.x] * wy[o.y];
            sum += w * h.x;
            weight += w;
        }
        sum = clamp(sum / max(weight, 0.05), lo, hi);
        weight = 1.0;
    }
    // Three frames together look at nine columns and nine rows of the pixel (EditorGrid.cpp): what none of the last three found open is closed, and its share goes at once. The number of
    // frames without anything open is kept with the sample count (64 x)
    float before = texelFetch(u_CoverageHistory, clamp(ivec2(floor(p + 0.5)), ivec2(0), hsz - 1), 0).g;
    bool open = c > 0.001;
    CQ_BRANCH if (!open)
    {
        // (or right beside it: the gap moves on to the next pixel)
        vec2 slope = u_PlaneInvW.xy * 2.0 / (float(u_ExactFactor) * u_OutputSize);
        float iw = PlaneInvW(((first + 0.5) / float(u_ExactFactor) - u_ExactJitter) / u_OutputSize * 2.0 - 1.0);
        const vec4 X = vec4(0.0, 1.0, 1.0, 0.0), Y = vec4(1.0, 1.0, 0.0, 0.0);
        vec4 beside = GridShown(iw + slope.x * (X - 2.0) + slope.y * Y, pull, left) + GridShown(iw + slope.x * (X + 3.0) + slope.y * Y, pull, right)
                    + GridShown(iw + slope.x * X + slope.y * (Y - 2.0), pull, below) + GridShown(iw + slope.x * X + slope.y * (Y + 3.0), pull, above);
        open = dot(beside, vec4(1.0)) > 0.5;
    }
    float missed = open ? 0.0 : min(floor(before / 64.0 + 1e-3) + 1.0, 3.0);
    float held = missed > 2.5 ? 0.0 : sum / weight;
    n = max(n, 1.0);
    return vec2(mix(c, held, min(n / (n + 1.0), 0.75)), min(n + 1.0, 1.0 / (1.0 - 0.75)) + 64.0 * missed);
}

// Does the exact depth show the same surfaces as the scene in this pixel: the nearest of the 4 samples of the scene's jittered depth in
// this pixel is compared with the range of the exact depth's samples around it (one internal pixel + the jitter). If there is a nearer
// surface in the scene (an unrecorded draw: a billboard, an alpha-tested instance, a graph-clipped material) or if all exact depth
// samples around are in front of the scene (a surface not in the scene) this pixel is found from the scene depth. In the thin gap
// between cubes the exact depth is used, since there is cube depth around even if the scene sample falls on a cube
// own: the nearest / farthest of the pixel's own samples (ExactCoverage). They answer the question almost everywhere: more samples can only bring the
// nearest closer and the farthest farther. Only where they do not (the edge of an object) are the samples around the pixel read, until both conditions
// hold; the answer is the same as with the range of all the surroundings (two extra passes over the whole screen before)
bool ExactMatchesScene(vec2 fragCoord, vec2 own)
{
    ivec2 sz = textureSize(u_SceneDepth, 0);
    vec2 uv = fragCoord / u_OutputSize;
    vec2 p = (uv + u_JitterNDC * 0.5) * vec2(sz) - 0.5;
    ivec2 b = ivec2(floor(p));
    float nearestDepth = 1.0;
    for (int k = 0; k < 4; ++k)
    {
        ivec2 t = clamp(b + ivec2(k & 1, k >> 1), ivec2(0), sz - 1);
        nearestDepth = min(nearestDepth, CQ_SCENE_DEPTH(texelFetch(u_SceneDepth, t, 0).r));
    }
    float sceneNear = LinearDistance(nearestDepth);
    float farLimit = sceneNear * 0.97 - 0.01;
    bool nearOk = sceneNear >= own.x * 0.97 - 0.01;
    bool farOk = own.y >= farLimit;
    CQ_BRANCH if (nearOk && farOk)
        return true;
    // The samples of the (2 r + 1)^2 output pixels around, in 2 x 2 blocks (at an odd size the last ones overlap); beyond the image's edge the edge's own
    int side = (2 * u_ExactRadius + 1) * u_ExactFactor;
    int blocks = (side + 1) / 2;
    vec2 first = (floor(fragCoord) - float(u_ExactRadius)) * float(u_ExactFactor) + 1.0;
    vec2 texel = 1.0 / vec2(textureSize(u_ExactDepth, 0));
    // (Eight blocks side by side: one after the other every pixel at an edge waited for up to 64 reads)
    CQ_LOOP for (int i = 0; i < blocks * blocks; i += 8)
    {
        vec4 nearest = vec4(1.0), farthest = vec4(0.0);
        for (int k = 0; k < 8; ++k)
        {
            int at = min(i + k, blocks * blocks - 1);
            vec4 g = CQ_SCENE_DEPTH(textureGather(u_ExactDepth, (first + vec2(min(ivec2(at % blocks, at / blocks) * 2, ivec2(side - 2)))) * texel, 0));
            nearest = min(nearest, g);
            farthest = max(farthest, g);
        }
        vec4 dn = mix(u_ProjZ.y / (nearest * 2.0 - 1.0 + u_ProjZ.x), vec4(1e30), greaterThanEqual(nearest, vec4(1.0)));
        vec4 df = mix(u_ProjZ.y / (farthest * 2.0 - 1.0 + u_ProjZ.x), vec4(1e30), greaterThanEqual(farthest, vec4(1.0)));
        nearOk = nearOk || any(lessThanEqual(dn * 0.97 - 0.01, vec4(sceneNear)));
        farOk = farOk || any(greaterThanEqual(df, vec4(farLimit)));
        CQ_BRANCH if (nearOk && farOk)
            return true;
    }
    return false;
}

// A single frame's coverage changes with the jitter at an object's edge (which sample the edge falls on changes every other frame): there would be a thin
// shimmer at the edges. The coverage is reprojected from the previous frame's place of the point on the grid plane (exact since the plane is known)
// and accumulated; clipped to the minimum / maximum of the plus-shaped neighbourhood (no trail at a moving object's edge,
// the coverage is exactly 1 / 0 where it is fully open / closed). The lines themselves are recomputed every frame, they do not accumulate
// Returns: x the coverage, y the sample count in the history (the pixel's cumulative mean while the camera is still: the n-th sample's share is 1 / n)
vec2 TemporalCoverage(vec3 world, float pull)
{
    vec2 px = gl_FragCoord.xy;
    float c = SceneCoverageAt(px, pull);
    float lo = c, hi = c;
    for (int k = 0; k < 4 * u_LoopOne; ++k)
    {
        vec2 o = k == 0 ? vec2(1.0, 0.0) : k == 1 ? vec2(-1.0, 0.0) : k == 2 ? vec2(0.0, 1.0) : vec2(0.0, -1.0);
        float v = SceneCoverageAt(px + o, pull);
        lo = min(lo, v);
        hi = max(hi, v);
    }
    if (u_CoverageHistoryValid == 0)
        return vec2(c, 1.0);
    // The object moved, appeared or left (deleted / hidden / dragged) in this pixel or its 3x3 neighbourhood: the coverage in the
    // history belongs to that object, this frame's coverage is used (291 / 292). The neighbourhood clipping only fixed the moving
    // edge; at a static coverage edge like the foot of a wall (both 0 and 1 in the plus neighbourhood) the "covered" share left by a
    // deleted cube or one dragged over the wall stayed at 93 % weight, and the grid lines appeared slowly for about 1 second in the
    // cube's place
    if (u_HasObjectVelocity == 1)
    {
        ivec2 vsz = textureSize(u_ObjectVelocity, 0);
        ivec2 vc = clamp(ivec2(px / u_OutputSize * vec2(vsz)), ivec2(0), vsz - 1);
        for (int k = 0; k < 9; ++k)
            if (texelFetch(u_ObjectVelocity, clamp(vc + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), vsz - 1), 0).w > 0.5)
                return vec2(c, 1.0);
    }
    vec4 prev = u_PrevViewProjection * vec4(world, 1.0);
    if (prev.w <= 0.0)
        return vec2(c, 1.0);
    vec2 puv = prev.xy / prev.w * 0.5 + 0.5;
    if (any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return vec2(c, 1.0);
    float h = texture(u_CoverageHistory, puv).r;
    // The g channel: the sample count (at most 63) + 64 x (2 x the flicker counter + clipped from above in the last frame); exact up to 2048
    // in 16-bit float. The packed value is read unfiltered (nearest texel): a bilinear read mixed the counters of neighbouring pixels
    ivec2 hsz = textureSize(u_CoverageHistory, 0);
    float countAndBits = texelFetch(u_CoverageHistory, clamp(ivec2(puv * vec2(hsz)), ivec2(0), hsz - 1), 0).g;
    if (countAndBits < 0.5)
        return vec2(c, 1.0);   // no line was here in the previous frame
    float bits = floor(countAndBits / 64.0 + 1e-3);
    float n = max(countAndBits - bits * 64.0, 1.0);
    float flicker = floor(bits * 0.5 + 1e-3);
    bool clampedBefore = bits - flicker * 2.0 > 0.5;
    if (u_CoverageStill == 1)
    {
        // While the camera is still the history is clipped only from above (the grid hides at once behind a newly appearing object). A thin
        // object (the post of the target board) is thinner than a pixel at the internal resolution: in some frames of the jitter it falls on
        // no depth sample, the plus neighbourhood looks fully "open" and clipping from below threw the accumulated share to 1; the axis line
        // passing behind the post appeared and disappeared frame by frame (TAA + NIS). An object moving / deleted / hidden already takes this
        // frame's share above with the velocity buffer. 337 / 353: in a thin opening (between cubes) the reverse happened: in some frames of
        // the jitter no depth sample fell into the gap, the plus neighbourhood looked fully "covered", and clipping from above threw the
        // accumulated share to 0; the axis line seen through the gap disappeared once and came back slowly with the 18-frame jitter cycle
        // (101 -> 47 levels). The clipping is not done on a pixel that comes and goes every other frame (with a counter like TAA's flicker
        // hold); on a pixel clipped continuously (a really new object) it is done at once as before
        bool wouldClamp = h > hi + 0.02;
        flicker = clamp(flicker - 1.0 + ((wouldClamp != clampedBefore) ? 6.0 : 0.0), 0.0, 12.0);
        if (flicker < 6.0)
            h = min(h, hi);
        // A pixel reset while still (the place of an opened / deleted object) first settles with the equal-weight mean of its own samples,
        // then goes on with 93 % history. A longer accumulation (up to 98 %) left the line at the foot of the wall dotted for a second in
        // the place of a deleted cube
        return vec2(mix(c, h, min(n / (n + 1.0), 0.93)), min(n + 1.0, 63.0) + 64.0 * (flicker * 2.0 + (wouldClamp ? 1.0 : 0.0)));
    }
    // While moving it is clipped from both sides to the plus neighbourhood with a fixed weight (u_CoverageFeedback). 353: while going back and forth the axis line
    // seen between the cubes disappeared frame by frame for the same reason: the clipping is not done on a pixel that comes and goes every other frame (the counter above);
    // it is done on a pixel where the edge really shifts (parallax, clipped continuously)
    // 355: while moving the counter does not skip the clipping: since the edge shifts every frame the counter rose fast, and the old unclipped "open" share
    // left a piece of grid line on top of the cubes. This path is now used only on pixels where the exact depth does not match the scene
    // (thin gaps are correct with the exact depth); the counter is updated to be used while still
    bool wouldClampM = h > hi + 0.02 || h < lo - 0.02;
    flicker = clamp(flicker - 1.0 + ((wouldClampM != clampedBefore) ? 6.0 : 0.0), 0.0, 12.0);
    h = clamp(h, lo, hi);
    return vec2(mix(c, h, u_CoverageFeedback), min(n + 1.0, 1.0 / (1.0 - u_CoverageFeedback)) + 64.0 * (flicker * 2.0 + (wouldClampM ? 1.0 : 0.0)));
}

// A single axis line (a constant pixel width). Coverage over the pixel area (a box filter): the screen-space distance to the line (the length of the derivative
// vector; fwidth's |dx| + |dy| changes the thickness on a slanted line) and a 1-pixel linear transition. With this profile the total density across the pixels
// is always 'pixels' independent of the line's subpixel position (214: the old flat core + a smoothstep edge jumped by 5-10 %, at most 24 % in brightness
// and between 2 <-> 3 pixels in thickness from frame to frame as the line slid on screen while moving away / closer)
// 214 (second part): the line box is convolved with the tent filter of the pixel footprint (radius 1 pixel). With the box + 1-pixel linear edge
// profile the total density was constant but as the line slid subpixel it went back and forth between "3 full pixels" and "2 full + 2 half pixels":
// the visible thickness (the RMS width) changed by 15.5 %, and the red axis grew and shrank slightly while zooming in and out. The sampled width of the
// tent-filtered box is independent of the shift (0 %), its peak is 1 and its total is still 'pixels'
float TentCDF(float x)
{
    return x <= -1.0 ? 0.0 : x <= 0.0 ? 0.5 * (x + 1.0) * (x + 1.0) : x <= 1.0 ? 1.0 - 0.5 * (1.0 - x) * (1.0 - x) : 1.0;
}
float AxisLine(float distPx, float pixels)
{
    // (a line at least 2 pixels wide: the first term is always 1)
    return clamp((pixels >= 2.0 ? 1.0 : TentCDF(distPx + pixels * 0.5)) - TentCDF(distPx - pixels * 0.5), 0.0, 1.0);
}

void main()
{
    vec3 dir = v_Mid - v_Near;
    float denom = (u_Plane == 0) ? dir.y : dir.z;
    if (abs(denom) < 1e-8)
        discard;
    float t = (u_Plane == 0) ? -v_Near.y / denom : -v_Near.z / denom;
    if (t < 0.0)
        discard;

    vec3 world = v_Near + t * dir;
    vec2 coord = (u_Plane == 0) ? world.xz : world.xy;

    vec4 clip = u_ViewProjection * vec4(world, 1.0);
    float ndcDepth = clip.z / clip.w;
    if (ndcDepth > 1.0)
        discard;
    float gridDepth = ndcDepth * 0.5 + 0.5;
    float pull = 0.0;
    if (u_Background == 0)
    {
        // No equal-depth fight (z-fighting) with the ground: the grid is pulled toward the camera only as much as needed:
        //   - the quantisation error of the depth buffer (grows with the square of the distance),
        //   - with MSAA only: the sample positions are up to half a pixel away from the pixel centre, over which the ground's distance along the ray
        //     changes by fwidth(gridDist) / 2 (large at a grazing view, small from above).
        // On a single-sample target (TAA / FSR / SMAA / FXAA jitter included) the scene depth is at the pixel's own (jittered) centre;
        // the grid is drawn with the same jitter and the ray of every depth sample is rebuilt exactly in the final image, so that margin is not needed.
        // 297: that margin was applied in a non-MSAA view too: beyond about 30 m it exceeded 3 cm and showed the grid on top of the Parkour
        // platform (P1) 3 cm above y = 0, and the grid disappeared when getting closer. (There used to be a linear 0.15 % margin with distance too:
        // for the same reason it showed through the track's asphalt.) Since the depth test is done per sample, the edges of objects like walls, boxes
        // and stairs stay clean.
        float gridDist = length(world - u_CameraPos);
        float slope = u_SampleSpread == 1 ? min(fwidth(gridDist), gridDist * 0.05) : 0.0;
        pull = max(0.002, 0.75 * slope) + (u_DepthErrorQuad * gridDist * gridDist + u_DepthErrorConst) * 2.0;
#ifndef CQ_GRID_COMPOSITE
        vec4 pc = u_ViewProjection * vec4(world - normalize(dir) * pull, 1.0);
        gridDepth = clamp(pc.z / pc.w * 0.5 + 0.5, 0.0, 1.0);
#endif
    }
#ifndef CQ_GRID_COMPOSITE
    // In background mode the grid stays right in front of the sky: everything in the scene shows in
    // front of it
    gl_FragDepth = u_Background == 1 ? 0.99999 : gridDepth;
#endif

    // Distance fade (scaled by the camera height)
    float fade = u_Opacity;
    if (u_Orthographic == 0)
    {
        float height = abs((u_Plane == 0) ? u_CameraPos.y : u_CameraPos.z);
        float fadeEnd = u_FadeDistance > 0.0 ? u_FadeDistance : max(150.0, height * 80.0);
        float dist = length(world - u_CameraPos);
        fade *= 1.0 - smoothstep(fadeEnd * 0.35, fadeEnd, dist);

        // Fade the grid out at angles near the horizon (no flicker)
        float grazing = abs(normalize(dir)[(u_Plane == 0) ? 1 : 2]);
        fade *= smoothstep(0.0, 0.06, grazing);
    }
    vec2 dCoord = fwidth(coord);
    // The distance to the two axes in pixels
    vec2 axisPx = abs(coord) / max(sqrt(dFdx(coord) * dFdx(coord) + dFdy(coord) * dFdy(coord)), vec2(1e-12));
#ifdef CQ_GRID_COMPOSITE
    // Nothing is written where there is no line: the final image is there already, and the coverage is cleared to 0 (EditorGrid.cpp)
    // (The rest in the else: Direct3D's discard alone does not end the program)
    CQ_BRANCH if (fade < 0.002)
        discard;
    else
    {
#endif

    // LOD. The cell of level k is u_BaseSize * 10^k; its visibility depends only on that cell's pixel
    // size on screen (none below 6 px, full above 40 px). 4 levels are evaluated starting from the
    // smallest visible level: those outside the range already have a weight of 0 (below) or their lines
    // coincide with the upper ones (above), so the shift of the range creates no visible change.
    float worldPerPixel = max(max(dCoord.x, dCoord.y), 1e-7);
    float firstLevel = max(floor(log(worldPerPixel * 4.0 / u_BaseSize) / log(10.0)), 0.0);

    float alpha = 0.0;
    float majorness = 0.0;
    float size = u_BaseSize * pow(10.0, firstLevel);
    float cellPixels = size / worldPerPixel;
    vec2 toPixels = 1.0 / (6.0 * max(dCoord, vec2(1e-12)));
    for (int i = 0; i < 4; ++i, size *= 10.0, cellPixels *= 10.0)
    {
        float visible = smoothstep(4.0, 28.0, cellPixels);
        if (visible <= 0.0)
            continue;
        // The levels with large cells are more prominent (every 10th line): a little thicker and more
        // opaque; since this is a continuous function of the pixel size too, there is no jump in the
        // LOD transition
        float emphasis = smoothstep(60.0, 500.0, cellPixels);
        float lines = GridLines(coord / size, dCoord * (2.0 / size), toPixels * size, mix(1.0, 1.6, emphasis)) * visible;
        alpha = max(alpha, lines * mix(0.5, 0.85, emphasis));
        majorness = max(majorness, lines * emphasis);
    }
#ifdef CQ_GRID_COMPOSITE
    // Liste 4 item 2: between the lines (most of the ground near the camera) and where the grid has faded out (above) there is nothing to hide: no depth
    // is read. The lines lie still on the plane, so a line's own history (its surroundings within 1.5 pixels included) is always there; a count of 0
    // marks a pixel without one
    CQ_BRANCH if (!g_NearLine && min(axisPx.x, axisPx.y) >= 4.0)
        discard;
    else
    {
#endif
    vec3 color = mix(u_MinorColor, u_MajorColor, clamp(majorness, 0.0, 1.0));
    // On the dark grey ground of the 2D view the same opacity stays too bright (since blending is in linear
    // space, light lines look even brighter); the axis lines are not affected
    if (u_Plane == 1)
        alpha *= 0.25;

    // Axis lines (AxisLine: up to 2.5 pixels from the axis)
    vec3 xAxisColor = vec3(0.93, 0.26, 0.28);
    vec3 secondAxisColor = (u_Plane == 0) ? vec3(0.25, 0.48, 0.96) : vec3(0.42, 0.85, 0.30);
    // 3 pixels: the same visual weight (total density) as the old flat 2-pixel core + 1-pixel soft edges
    float axisA = AxisLine(axisPx.y, 3.0);   // along the X axis (z=0 / y=0)
    float axisB = AxisLine(axisPx.x, 3.0);   // along the Z (or Y) axis (x=0)
    if (axisA > 0.0 || axisB > 0.0)
    {
        // The axis over the grid with "over" compositing: its contribution is proportional to the coverage (it used to be non-linear in
        // coverage at the edge pixels with an sRGB colour blend and alpha = max(...), and the brightness changed as the line moved)
        vec3 axisColor = axisA >= axisB ? xAxisColor : secondAxisColor;
        float axisAlpha = max(axisA, axisB) * 0.95;
        // The colours are sRGB-encoded, the composite pass blends in linear space: "over" in linear
        // space too
        vec3 premul = SRGBToLinear(axisColor) * axisAlpha + SRGBToLinear(color) * alpha * (1.0 - axisAlpha);
        alpha = axisAlpha + alpha * (1.0 - axisAlpha);
        color = LinearToSRGB(premul / max(alpha, 1e-6));
    }

    alpha *= fade;
#ifdef CQ_GRID_COMPOSITE
    // 355: if the exact depth matches the scene the coverage comes from it (and that is written into the history too: if the pixel later
    // returns to the scene depth it goes on from there), otherwise from the scene depth
    bool exactHere = false;
    float exactCover = 0.0;
    vec2 exactOwn = vec2(1e30);
    g_PullAlong = dot(vec3(u_ViewProjection[0][3], u_ViewProjection[1][3], u_ViewProjection[2][3]), normalize(dir));
    CQ_BRANCH if (u_HasExact == 1)
    {
        exactCover = ExactCoverage(ivec2(gl_FragCoord.xy), pull, exactOwn);
        exactHere = ExactMatchesScene(gl_FragCoord.xy, exactOwn);
    }
    vec2 coverage;
    CQ_BRANCH if (exactHere)
        coverage = u_CoverageStill == 1 ? ExactAccumulate(exactCover) : ExactFollow(exactCover, exactOwn, dir, pull);
    else
        coverage = TemporalCoverage(world, pull);
    float cover = coverage.x;
    CoverageOut = coverage;
    float a = alpha * cover;
    vec4 below = texelFetch(u_Below, ivec2(gl_FragCoord.xy), 0);
    FragColor = a < 0.002 ? below : vec4(LinearToSRGB(mix(SRGBToLinear(below.rgb), SRGBToLinear(color), a)), below.a);
    }
    }
#else
    if (alpha < 0.002)
        discard;

    if (u_LinearOutput == 1)
        color = SRGBToLinear(color);
    FragColor = vec4(color, alpha);
#endif
}
