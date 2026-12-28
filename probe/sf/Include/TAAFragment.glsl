#define CQ_SMALL_FRAMES 1
#include "Include/SceneDepth.glsl"
// Native TAA (and FXAA / SMAA / SSAA with Temporal Stability): the fragment stage of TAA.cqsh, TAAStill.cqsh and TAAMove.cqsh

// Liste 4 (the Intel HD 620 laptop): the HLSL compiler (FXC) of the Direct3D path flattened most of this file's branches (276 in the HLSL, 50 left
// in the bytecode: both sides computed and selected), and the driver needed 20-25 % more registers than for the same code on Vulkan (RADV's
// demand through DXVK: TAAMove 117 vector registers against 98, the still program 109 against 87; an Intel GPU has 128 per thread at SIMD8, its
// inputs and constants included, and spills to memory beyond them). Every branch and
// loop here keeps its control flow there (GL_EXT_control_flow_attributes: [branch] / [loop] in the HLSL): 105 / 97 registers, the same arithmetic
// (the selected side is the one computed), the same image. Only on the Direct3D translation layers (CQ_EXPLICIT_LOD, set by the shader compiler
// for DxGL / D12GL; part of the shader cache key): OpenGL (Mesa honours the hints too: on the RX 580 the moving program grew 3 % with more
// spilled scalars) and Vulkan compile exactly as before
#extension GL_EXT_control_flow_attributes : enable
#if defined(CQ_EXPLICIT_LOD) && defined(GL_EXT_control_flow_attributes)
#define CQ_BRANCH [[dont_flatten]]
#define CQ_LOOP [[dont_unroll]]
#else
#define CQ_BRANCH
#define CQ_LOOP
#endif

#include "Include/Common.glsl"
#include "Include/FrameData.glsl"
#include "Include/GatherCompat.glsl"
#include "Include/HistoryGrowth.glsl"
#include "Include/HalfFloat.glsl"

layout(location = 0) out vec4 FragColor;
// Shadow state: y = this pixel's sun shadow (the next frame compares it); x unused
layout(location = 1) out vec4 StateOut;   // x motion share (the last pass FXAA), y sun shadow + 2 x history age, z stillness age (frames)
// Liste 1 item 8: the outputs every frame writes come first and in a row (0 history, 1 state, 2 coverage), then the ones only some frames
// bind (3 the separate display, 4 the debug view): no empty draw buffer below a bound one (PostProcessEffects.cpp). The framebuffer used
// to bind 0, 1 and 4 (and 3) with the debug slot 2 empty; with radeonsi from Mesa 26.1 the outputs after the empty slot were lost and the
// image froze while TAA was on
layout(location = 3) out vec4 DisplayOut; // the colour shown on screen (separate from the history in a pixel under smoke; unused without a mask)
layout(location = 4) out vec4 DebugOut;   // r.TAADebug: the pixel's history path (not written into the history, only shown)
// 356: the pixel's geometry coverage (the share of its jittered samples falling on a scene object), accumulated with the same filter and
// the same history weight as its colour. Composite applies the Neutral tone mapper's base offset (not applied to the sky) by it: a
// binary decision used to be made from this frame's jittered depth; while an edge pixel against the sky was averaged over time in colour
// (surface + sky), in the frames where the jitter sample fell on the sky the offset was removed, and the cube's edge flashed by ~11
// levels every fourth frame
layout(location = 2) out vec4 CoverageOut;
uniform sampler2D u_CoverageHistory;
uniform int u_HasCoverageHistory = 0;
#ifdef CQ_TAA_REGION
vec2 v_UV;                        // the pixel's place: from gl_FragCoord (main), the same value in both draws of a frame drawn by regions
#else
in vec2 v_UV;
#endif

uniform sampler2D u_Current;
uniform sampler2D u_History;
uniform sampler2D u_Depth;
uniform mat4 u_InvViewProj;       // jittered (drawn this frame)
uniform vec2 u_ViewWTerms;        // of it: [2][3] + [3][3], 2 [2][3] (ViewW)
uniform mat4 u_PrevViewProj;      // the previous frame's unjittered matrix
uniform vec2 u_Texel;
// The 3x3 filter weights exp(-2.29 d^2) / exp(-4.5 d^2) depend only on this frame's jitter: computed once on the CPU (18 exp per pixel before)
uniform vec2 u_FilterW[9];      // x: the wide filter, y: the narrow one
uniform vec2 u_FilterWSum;      // the sums of the nine
uniform vec2 u_JitterUV;          // this frame's subpixel offset (uv)
uniform float u_Feedback = 0.9;
uniform int u_HistoryValid = 0;
uniform int u_HistoryCarry = 0;   // 386: the history is at the size before the resize (Maximize On Play): in the first frames new samples gain weight fast
uniform vec4 u_MovingRects[32];   // transparent objects / particles: the screen rectangles of those moving in this and the previous frame (uv)
uniform int u_MovingCount = 0;
uniform sampler2D u_GNormal;      // w >= 3.5: an opaque object moving this frame (the Renderer3D motion flag)
uniform int u_HasMotionFlag = 0;
uniform sampler2D u_State;        // the previous frame's shadow state (y: sun shadow)
uniform sampler2D u_GShadow;      // this frame's sun shadow (0 shadow .. 1 lit)
uniform int u_HasShadowMask = 0;
uniform vec2 u_ShadowFade = vec2(0.0);   // the shadow distance (the last cascade boundary, the view depth) and the width of the fade band
uniform vec4 u_ShadowBoxes[64];   // the world boxes of moving shadow casters (this + the previous frame): [2i] min, [2i+1] max
uniform int u_ShadowBoxCount = 0;
uniform vec4 u_ShadowGroups[12];  // the boxes in at most 6 groups of neighbours: [2i] the group's min and its first box, [2i+1] max and its last box + 1
// How far a shadow may slide in a frame, per view distance, for its history to slide along (Liste 6 item 4): eight pixels. That path is for slides of less
// than half a pixel on the surface; what moves faster than this (a walking player's weapon) never gets there, and TAAMoveRegions.cqsh can tell beforehand
uniform float u_SlideLimit = 0.0;
uniform int u_ShadowGroupCount = 0;
uniform vec3 u_TowardSun = vec3(0.0, 1.0, 0.0);
uniform sampler2D u_Velocity;     // object motion vectors: xy uv velocity (current - previous), z 1 exact / 0.5 approximate; x > 5000: none
uniform int u_HasVelocity = 0;
// OWN-1: every loop runs to n * cqLoopOne, 1 in every frame but not known at compile time (a texture's size, set in main; not a uniform: radeonsi also
// makes a variant of a program with the uniforms of loop bounds and ifs replaced by their values), so the loops are not unrolled: unrolled, the
// compiler fetched all the samples of a loop at once (the Lanczos-3 history sample's 36 texels above all) and the program needed all 256 vector
// registers. The same arithmetic in the same order. The still program is small enough: there the loops are unrolled
#if defined(CQ_TAA_QUIET) && CQ_TAA_CAMERA_STILL && !defined(CQ_TAA_STILL_SHORT)
const int cqLoopOne = 1;
#else
int cqLoopOne = 1;
#endif
// Direct3D (the translation layers DxGL / D12GL, CQ_EXPLICIT_LOD 1): every texture() of this file reads LOD 0 explicitly. The HLSL compiler (FXC) has to
// unroll a loop that holds a read needing derivatives and cannot do it when the bound is a uniform (error X3511 on Windows in 0.58.0: the TAA
// shaders did not link). The textures read here are render targets without mip levels, so the result is the same
#ifdef CQ_EXPLICIT_LOD
#define texture(s, uv) textureLod(s, uv, 0.0)
#endif
uniform int u_Debug = 0;          // 1: debug view (r.TAADebug): the pixel's history path as a colour
uniform sampler2D u_AONow;          // Liste 4 item 4: this drawing's blurred ambient occlusion
uniform sampler2D u_AOPrev;         // the previous drawing's (the frame the history comes from)
uniform int u_HasAOChange = 0;      // both are bound and the same size
uniform float u_AOReach = 1.2;      // how far the occlusion of an object reaches (2 x the AO radius: SSAO's range check)
uniform int u_CameraStill = 0;
uniform vec3 u_CameraPos;         // the camera's position in this and the previous frame (world): for the view direction rotation of a surface point
uniform vec3 u_PrevCameraPos;
uniform int u_EditRestart;        // 368: k-th draw of an edit warm-up's re-accumulation (1 .. phases + 1), 0 otherwise
// The temporal method variant: 0 TAA (and TXAA), 1 TSAA (two jitter positions, an equal mean of two
// frames), 2 TSSAA (id Tech 8TX: 8 jitter positions, standard variance clipping)
uniform int u_Variant = 0;
uniform int u_LightingFreeze = 0;    // a short light change (a muzzle flash: at most 6 frames): these frames are not written into the history, only shown
uniform int u_LightingChanged = 0;   // a point / spot light's power changed this frame (a muzzle flash; reported by the engine)
uniform int u_LightingSince = 1000;  // 382: frames since a light's power last changed
uniform float u_ProjScale = 1.0;     // this frame's focal length / the previous frame's (> 1 when the field of view narrows: right-click aim, a scope)
uniform int u_MinifyHold = 0;        // 327 / 328: only the field of view widened this frame (releasing the aim): the stillness age is kept
uniform sampler2D u_Reactive;     // the particle reactive mask (R: this frame's smoke / dust / spark coverage)
uniform int u_HasReactive = 0;    // 1: the camera is at its place in the previous frame (the motion of static surfaces is exactly zero)
uniform int u_HasTranslucency = 0;      // 397: the particles are not in u_Current; their layer is laid over the shown image
// OWN-1: compiled three times. TAA.cqsh: everything; TAAStill.cqsh / TAAMove.cqsh: a frame without any of the events below (no light change,
// particles, water, an edit warm-up, a resized history, a widening field of view or the debug view) with the camera still / moving, the
// events and the stillness folded in at compile time (the uniforms stay declared for the C++ side). The full program was 62 KB of code with
// 566 spilled scalar registers on GCN; the still one is 23 KB (75), the moving one 37 KB (177): the GPU's 32 KB instruction cache
#ifdef CQ_TAA_QUIET
#define u_Debug 0
// CQ_TAA_LIGHT: a frame in which a light's power changed (a muzzle flash, reported by the engine). A shot has four of them, and each ran the full program over the whole image: 10 ms
// instead of 1.5-4 (RX 580 at a low clock), a hitch at every shot
#ifdef CQ_TAA_LIGHT
#define u_LightingChanged 1
#else
#define u_LightingChanged 0
#define u_LightingFreeze 0
#endif
// CQ_TAA_REACTIVE: water or a moving transparent object is in reach (the full program drew those regions: 7 ms for most of a 1280 x 720 picture, RX 580)
#ifdef CQ_TAA_REACTIVE
#define u_HasReactive 1
#else
#define u_HasReactive 0
#endif
#define u_EditRestart 0
#define u_HistoryCarry 0
#define u_MinifyHold 0
#define u_CameraStill CQ_TAA_CAMERA_STILL
#endif
// Does this frame have a velocity buffer (the plain program below folds u_HasVelocity to 0)
bool VelocityInFrame() { return u_HasVelocity == 1; }
// Liste 4 item 2: a frame without events with a still camera is drawn in two parts. TAARegions.cqsh marks the 16x16 pixel regions with anything of a
// moving object in reach (its velocity, motion flag or rectangle, its shadow volume or occlusion, a stored sub-pixel offset). They run the whole
// program (TAAStill, CQ_TAA_REGION 1, drawn as rectangles over those regions: Include/TAARegionVertex.glsl); every other region runs the plain one
// (TAAStillPlain, CQ_TAA_REGION 0), in which those paths are folded out. In an unmarked region none of their conditions can be true, so the image is
// the same, pixel for pixel. On an Intel HD 620 the still program is 4098 instructions with 67 registers spilled to memory, its plain form 1600 with
// none; on the RX 580 TAA of a still frame took 1.03 ms before, 0.64 in two parts
#if defined(CQ_TAA_REGION) && CQ_TAA_REGION == 0
#define u_HasVelocity 0
#define u_HasMotionFlag 0
#define u_MovingCount 0
#define u_ShadowBoxCount 0
#define u_HasAOChange 0
#endif
uniform sampler2D u_TranslucencyLayer;  // this frame's particle layer (TransientLight mode 5: rgb the particles' own light, a their transmittance)
uniform sampler2D u_PrevDepth;    // the previous frame's scene depth (jittered): the disocclusion test
uniform int u_HasPrevDepth = 0;
uniform mat4 u_PrevInvViewProj;   // the previous frame's unjittered inverse view-projection
uniform mat4 u_ViewProjNow;       // this frame's unjittered view-projection

// 397: the shown colour (linear) with this pixel's particles laid over it (separate translucency). The particles over the scene:
// after = before x T + L (T the transmittance, L their own light), so over the anti-aliased image: shown x T + L. Adding only
// after - before put the jittered frame's aliasing back in under the smoke (- before x (1 - T)). The layer (L, T) is resolved before this
// pass (TransientLight mode 5): a faint layer is averaged with the previous frame's there (the jittered soft-particle fade over a sub-pixel
// gap made the gap blink)
vec4 WithTranslucency(vec4 shown)
{
    CQ_BRANCH if (u_HasTranslucency == 0)
        return shown;
    vec4 layer = texelFetch(u_TranslucencyLayer, ivec2(gl_FragCoord.xy), 0);
    vec3 rgb = shown.rgb * clamp(layer.a, 0.0, 1.0) + layer.rgb;
    return vec4(max(rgb, vec3(0.0)), shown.a);
}

// Does the ray from a point (inv: 1 / its direction) hit the box
bool RayHitsBox(vec3 p, vec3 inv, vec3 lo, vec3 hi)
{
    vec3 t1 = (lo - p) * inv;
    vec3 t2 = (hi - p) * inv;
    vec3 tn = min(t1, t2), tf = max(t1, t2);
    return min(min(tf.x, tf.y), tf.z) >= max(max(tn.x, tn.y), max(tn.z, 0.0));
}

// Is a world point in a moving object's shadow volume: does the ray from the point to the sun hit one of the boxes. Most pixels hit none: they
// test only the groups (every pixel tested all boxes before, a fifth of this pass in the FPS template's Game view)
// shift: how far that object's shadow slid on a level surface since the previous frame (world x, z; 1e6: not known)
bool InMovingShadow(vec3 p, out vec2 shift)
{
    shift = vec2(1e6);
    vec3 dir = u_TowardSun;
    dir = mix(dir, vec3(1e-6), lessThan(abs(dir), vec3(1e-6)));
    vec3 inv = 1.0 / dir;
    CQ_LOOP for (int g = 0; g < u_ShadowGroupCount; ++g)
    {
        vec4 groupLo = u_ShadowGroups[2 * g], groupHi = u_ShadowGroups[2 * g + 1];
        CQ_BRANCH if (!RayHitsBox(p, inv, groupLo.xyz, groupHi.xyz))
            continue;
        CQ_LOOP for (int i = int(groupLo.w); i < int(groupHi.w); ++i)
        {
            CQ_BRANCH if (RayHitsBox(p, inv, u_ShadowBoxes[2 * i].xyz, u_ShadowBoxes[2 * i + 1].xyz))
            {
                shift = vec2(u_ShadowBoxes[2 * i].w, u_ShadowBoxes[2 * i + 1].w);
                return true;
            }
        }
    }
    return false;
}

vec3 OctDecode(vec2 e)
{
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}

// Is a world point within reach of a moving object's box (its place this or the previous frame, the boxes InMovingShadow uses)
bool NearMovingBox(vec3 p, float reach)
{
    CQ_LOOP for (int g = 0; g < u_ShadowGroupCount; ++g)
    {
        vec4 groupLo = u_ShadowGroups[2 * g], groupHi = u_ShadowGroups[2 * g + 1];
        CQ_BRANCH if (any(lessThan(p, groupLo.xyz - vec3(reach))) || any(greaterThan(p, groupHi.xyz + vec3(reach))))
            continue;
        CQ_LOOP for (int i = int(groupLo.w); i < int(groupHi.w); ++i)
            CQ_BRANCH if (all(greaterThanEqual(p, u_ShadowBoxes[2 * i].xyz - vec3(reach))) && all(lessThanEqual(p, u_ShadowBoxes[2 * i + 1].xyz + vec3(reach))))
                return true;
    }
    return false;
}

vec3 RGBToYCoCg(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 YCoCgToRGB(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
vec3 Compress(vec3 c) { return c / (1.0 + Luminance(c)); }
vec3 Expand(vec3 c) { return c / max(1.0 - Luminance(c), 1e-4); }

// Lanczos-3 history sampling (6x6 taps). While moving the history is resampled with a subpixel shift every frame; with a
// half-pixel shift Catmull-Rom weakened the middle frequencies (a thin line, a cube gap, a pattern) by ~12 % per frame, and
// with 0.9 feedback this accumulated and halved the lines in motion (they opened up and whitened), and when stopping they
// accumulated again and sharpened. Lanczos-3 is almost lossless at the same frequencies; at an exact pixel position (while
// the camera is still) it copies the history as it is.
// The largest w of the 3x3 texels around t: four gathers (four texels each, the middle row and column twice) instead of nine reads. The common
// pixel only has to know that none of the nine is marked. Without textureGather (Include/GatherCompat.glsl) the nine reads
float MaxW3x3(sampler2D s, ivec2 t)
{
#ifdef CQ_NO_GATHER
    float m = -1e9;
    ivec2 last = textureSize(s, 0) - 1;
    CQ_LOOP for (int i = 0; i < 9 * cqLoopOne; ++i)
        m = max(m, texelFetch(s, clamp(t + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), last), 0).w);
    return m;
#else
    vec2 inv = 1.0 / vec2(textureSize(s, 0));
    vec4 m = max(max(textureGather(s, vec2(t) * inv, 3), textureGather(s, vec2(t + ivec2(1, 0)) * inv, 3)),
                 max(textureGather(s, vec2(t + ivec2(0, 1)) * inv, 3), textureGather(s, vec2(t + ivec2(1, 1)) * inv, 3)));
    return max(max(m.x, m.y), max(m.z, m.w));
#endif
}

// This frame's sun shadow, the mean of the 3x3 around the pixel
float ShadowMean()
{
#ifdef CQ_NO_GATHER
    float sum = 0.0;
    CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        sum += texture(u_GShadow, v_UV + vec2(float(k % 3 - 1), float(k / 3 - 1)) * u_Texel).r;
    return sum / 9.0;
#else
    vec2 inv = 1.0 / vec2(textureSize(u_GShadow, 0));
    vec2 t = floor(v_UV / inv);
    // A gather's x, y, z, w: the upper left, upper right, lower right, lower left texel
    vec4 a = textureGather(u_GShadow, t * inv), b = textureGather(u_GShadow, (t + vec2(1.0, 0.0)) * inv);
    vec4 c = textureGather(u_GShadow, (t + vec2(0.0, 1.0)) * inv), d = textureGather(u_GShadow, (t + vec2(1.0, 1.0)) * inv);
    return (a.x + a.y + a.z + a.w + b.y + b.z + c.x + c.y + d.y) / 9.0;
#endif
}

// The six Lanczos-3 weights of a history sample along one axis (texels -2 .. 3 around it, f: its place between texels 0 and 1) in two vectors,
// not in an array: Direct3D keeps an array that a loop indexes in "indexable" registers, slow memory on Intel's integrated GPUs.
// 3 sin(pi x) sin(pi x / 3) / (pi x)^2: sin(pi x) is the same for all six texels but its sign, and sin(pi x / 3) follows from one sine and cosine
float g_SkyEdge = 0.0;   // 1: the pixel is at an edge of a surface against the sky
void LanczosWeights(float f, out vec3 left, out vec3 right)
{
    float s = 0.30396355 * sin(3.14159265 * f), s3 = sin(1.04719755 * f), c3 = cos(1.04719755 * f);
    vec3 xl = vec3(-2.0, -1.0, 0.0) - f, xr = vec3(1.0, 2.0, 3.0) - f;
    left = s * (vec3(0.8660254, -0.8660254, 0.0) * c3 + vec3(-0.5, -0.5, 1.0) * s3) / max(xl * xl, vec3(1e-12));
    right = s * (vec3(0.8660254, -0.8660254, 0.0) * c3 + vec3(-0.5, -0.5, 1.0) * s3) / max(xr * xr, vec3(1e-12));
    // At a texel's centre the weight is exactly 1
    left.z = abs(xl.z) < 1e-4 ? 1.0 : left.z;
    right.x = abs(xr.x) < 1e-4 ? 1.0 : right.x;
    // The six weights' centre lies up to 0.02 pixels beside f (the kernel is cut off at three texels). The history is sampled anew every frame: at an
    // edge against the sky, whose history keeps the most weight, the sum of these small shifts moved the sliding edge by up to 0.4 pixels. A little
    // weight moved over the four middle texels puts the centre exactly at f; spread like this it leaves the finest detail's strength as it is
    float beside = g_SkyEdge * 0.5 * (dot(left, xl) + dot(right, xr));
    vec2 moved = vec2(beside * (1.0 - f), beside * f);
    left.yz += moved;
    right.xy -= moved;
}
// One history texel in the compressed space, t limited to the picture
vec3 HistoryTexel(int x, int y, int xMax) { return Compress(max(texelFetch(u_History, ivec2(clamp(x, 0, xMax), y), 0).rgb, vec3(0.0))); }

vec3 SampleHistory(vec2 uv)
{
    ivec2 hsz = textureSize(u_History, 0);
    vec2 pos = uv * vec2(hsz) - 0.5;
    vec2 base = floor(pos);
    vec2 f = pos - base;
    // A still camera reads the history at an exact texel centre: every Lanczos weight but the middle one is zero (Lanczos3 snaps to 1 within 1e-4
    // of a texel, the others are below the half-float history's precision there), so one fetch gives the same value as the 36 + 16 fetches
    {
        vec2 r = f - floor(f + 0.5);
        CQ_BRANCH if (max(abs(r.x), abs(r.y)) < 1e-4)
            return max(texelFetch(u_History, clamp(ivec2(base + floor(f + 0.5)), ivec2(0), hsz - 1), 0).rgb, vec3(0.0));
    }
    vec3 xLeft, xRight, yLeft, yRight;
    LanczosWeights(f.x, xLeft, xRight);
    LanczosWeights(f.y, yLeft, yRight);
    float weightX = dot(xLeft + xRight, vec3(1.0)), weightY = dot(yLeft + yRight, vec3(1.0));
    // Sampling is done in a compressed space (close to the brightness on screen), the result is expanded back to linear. In linear HDR
    // a mix of a bright sky and a dark wall looks very close to the sky on screen: while moving, the resampling every frame lightened
    // the edge into the dark surface, and this accumulated and left a white line on the top edge of dark walls against the sky while
    // running (gone when stopping). While the camera is still (an exact texel position) the result is the same
    // Ringing prevention: the negative lobes produce an under / overshoot at a sharp edge (the wall top / sky); the result
    // is limited to the range of the inner 4x4 texels (instead of 2x2: the peak darkness of a thin line falling between two texels is kept, a
    // large overshoot is still clipped). A row of six texels at a time: 36 separate steps of a loop spent most of their instructions on the
    // loop itself and on choosing the weight
    vec3 sum = vec3(0.0);
    vec3 lo = vec3(1e9), hi = vec3(-1e9);
    ivec2 b = ivec2(base);
    CQ_LOOP for (int j = 0; j < 6 * cqLoopOne; ++j)
    {
        int y = clamp(b.y + j - 2, 0, hsz.y - 1);
        vec3 t = HistoryTexel(b.x - 1, y, hsz.x - 1);
        vec3 row = t * xLeft.y, rowLo = t, rowHi = t;
        t = HistoryTexel(b.x, y, hsz.x - 1);
        row += t * xLeft.z; rowLo = min(rowLo, t); rowHi = max(rowHi, t);
        t = HistoryTexel(b.x + 1, y, hsz.x - 1);
        row += t * xRight.x; rowLo = min(rowLo, t); rowHi = max(rowHi, t);
        t = HistoryTexel(b.x + 2, y, hsz.x - 1);
        row += t * xRight.y; rowLo = min(rowLo, t); rowHi = max(rowHi, t);
        row += HistoryTexel(b.x - 2, y, hsz.x - 1) * xLeft.x + HistoryTexel(b.x + 3, y, hsz.x - 1) * xRight.z;
        CQ_BRANCH if (j >= 1 && j <= 4)
        {
            lo = min(lo, rowLo);
            hi = max(hi, rowHi);
        }
        sum += row * yLeft.x;
        // The next row's weight moves to the front
        yLeft = vec3(yLeft.yz, yRight.x);
        yRight = yRight.yzz;
    }
    float wsum = weightX * weightY;
    return Expand(clamp(max(sum / max(wsum, 1e-4), vec3(0.0)), lo, hi));
}

// Sub-pixel offset history (see main): a stored sub-pixel offset (-0.5 .. 0.5 pixels, 6 bits) and motion (-0.5 .. 0.5 pixels a frame,
// 5 bits) per axis packed into one integer of a half-float channel (1 .. 1983, exact; 0: no offset history)
float PackOffset(float offsetPx, float velPx)
{
    float qo = floor((clamp(offsetPx, -0.5, 0.5) + 0.5) * 62.0 + 0.5);
    float qv = floor((clamp(velPx, -0.5, 0.5) + 0.5) * 30.0 + 0.5);
    return 1.0 + qo + 64.0 * qv;
}

vec2 UnpackOffset(float code)   // x the offset, y the motion (pixels)
{
    float v = floor(code + 0.5) - 1.0;
    float qv = floor(v / 64.0);
    return vec2((v - 64.0 * qv) / 62.0 - 0.5, qv / 30.0 - 0.5);
}

// OWN-1: the 3x3 samples are fetched again where they are needed later (the same texture() call, the same value) instead of being kept
// in arrays (a loop that is not unrolled would index them dynamically)
vec2 SampleUV(int k) { return v_UV + vec2(k % 3 - 1, k / 3 - 1) * u_Texel; }
vec3 SampleLin(int k)
{
    vec3 lin = max(texture(u_Current, SampleUV(k)).rgb, vec3(0.0));
    return any(isnan(lin)) ? vec3(0.0) : lin;
}
vec3 SampleYCoCg(int k)
{
    vec3 raw = Compress(SampleLin(k));
    return RGBToYCoCg(any(isnan(raw)) ? vec3(0.0) : raw);
}
// This frame's 3x3 with the wide filter (u_FilterW's x), as ResolveTAA's loop adds it up. The few pixels that need it later add it up again: kept in registers across the reads of the history, it
// made TAAMove need 256 instead of 128
vec3 WideColour()
{
    vec3 sum = vec3(0.0);
    CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        vec3 raw = Compress(max(texture(u_Current, SampleUV(k)).rgb, vec3(0.0)));
        sum += (isnan(raw.r + raw.g + raw.b) ? vec3(0.0) : raw) * u_FilterW[k].x;
    }
    return sum / max(u_FilterWSum.x, 1e-4);
}
float SampleDepth(int k) { return CQ_SCENE_DEPTH(texture(u_Depth, SampleUV(k)).r); }
float AxisDepth(int k)
{
    // left, right, up, down 1; right, left, down, up 2 pixels away
    float len = k < 4 ? 1.0 : 2.0;
    float side = (k == 0 || k == 2 || k == 5 || k == 7) ? -len : len;
    return CQ_SCENE_DEPTH(texture(u_Depth, v_UV + ((k & 2) == 0 ? vec2(side, 0.0) : vec2(0.0, side)) * u_Texel).r);
}

// The view distance of a depth buffer value (clip space w), put together from the far plane on. It depends on the depth alone: what the place on screen adds
// to the product with the inverted matrix is that matrix's rounding, and the product subtracts two almost equal numbers. In two programs that should give the
// same, a far surface was up to a thousandth nearer or farther
// The two terms come from the CPU: made of the matrix here, they stay in registers through the whole program, TAAMove.cqsh needs 256 instead of 128 and one
// group of pixels runs at a time instead of two (RX 580: 0.53 ms instead of 0.37)
float ViewW(float depth) { return 1.0 / max(abs(u_ViewWTerms.x - u_ViewWTerms.y * (1.0 - depth)), 1e-8); }

// The depth's change per step on the surface of the sample at uv (depth d), 0 when it is not a plane there (the depth buffer is linear in
// screen space on a plane). Both neighbours with the same change are that plane; otherwise the neighbour towards the pixel (side), then the
// other one, each confirmed by the sample after it: at a silhouette and past a thin post the next surface is a jump that the sample after
// it does not continue
float DepthSlope(vec2 uv, float d, vec2 stepUV, float side)
{
    vec2 s = side < 0.0 ? -stepUV : stepUV;
    float da = CQ_SCENE_DEPTH(texture(u_Depth, uv + s).r), db = CQ_SCENE_DEPTH(texture(u_Depth, uv - s).r);
    float a = da - d, b = d - db;
    float g = 0.0;
    CQ_BRANCH if (abs(a - b) <= 0.25 * min(abs(a), abs(b)) + 2e-7)
        g = a;
    else
    {
        float a2 = CQ_SCENE_DEPTH(texture(u_Depth, uv + 2.0 * s).r) - da, b2 = db - CQ_SCENE_DEPTH(texture(u_Depth, uv - 2.0 * s).r);
        g = abs(a2 - a) <= 0.25 * abs(a) + 2e-7 ? a : abs(b2 - b) <= 0.25 * abs(b) + 2e-7 ? b : 0.0;
    }
    return side < 0.0 ? -g : g;
}

// Disocclusion (from the previous frame's depth): the pixel's own point (its unjittered place this frame uv, its place in the
// previous frame prevUV, its distance prevW) was behind a clearly nearer surface in the previous frame (even the farthest of the
// previous depth's 2x2 footprint is near) and that surface moved at least 1.5 pixels away from this point this frame. The alpha in
// the history is the 3x3's nearest distance and the history is taken with the nearest depth's motion: a background pixel adjoining
// the occluder's edge took the occluder's motion and carried its colour (when coming out from behind a wall, notches on the top edge
// of the far wall in front, vertical scratches in the sky). A subpixel wobble of the same edge with head bob (the wall top / sky)
// does not count as a disocclusion. The return value is the occluder's shift relative to this point (pixels; -1 if there is no
// occluder), occW the occluder's distance
float RevealShift(vec2 uv, vec2 prevUV, float prevW, out float occW)
{
    occW = 1e9;
    CQ_BRANCH if (any(lessThan(prevUV, vec2(0.0))) || any(greaterThan(prevUV, vec2(1.0))))
        return -1.0;
    ivec2 psz = textureSize(u_PrevDepth, 0);
    vec2 pp = prevUV * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    vec4 before = CQ_SCENE_DEPTH(textureGather(u_PrevDepth, vec2(p0 + 1) / vec2(psz), 0));
    float dmax = max(max(before.x, before.y), max(before.z, before.w));
    occW = ViewW(dmax);
    CQ_BRANCH if (dmax >= 1.0 || occW >= prevW * 0.85 - 0.05)
        return -1.0;
    float dq = CQ_SCENE_DEPTH(texelFetch(u_PrevDepth, clamp(ivec2(prevUV * vec2(psz)), ivec2(0), psz - 1), 0).r);
    vec4 q = u_PrevInvViewProj * vec4(prevUV * 2.0 - 1.0, dq * 2.0 - 1.0, 1.0);
    q /= q.w;
    vec4 qn = u_ViewProjNow * q;
    CQ_BRANCH if (qn.w <= 0.0)
        return 1e3;
    return length((qn.xy / qn.w * 0.5 + 0.5 - uv) / u_Texel);
}

// Debug: the path colour is blended with the scene's brightness (so the place can be told)
vec4 DebugColor(vec3 compressedRGB, vec3 tint, float alpha)
{
    float l = clamp(dot(compressedRGB, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
    return vec4(Expand(mix(vec3(l), tint, 0.65)), alpha);
}

// Liste 6 item 3: the background share of an edge pixel. The history is carried by the nearest surface (a post), and the background seen beside it in the
// same pixels came along, although it moves differently on the screen: walking toward a target, its post slides against the wall behind it by only
// ~0.05 pixels a frame, but over the 25-60 frames of the history that is 1-3 pixels, so the sky hung down over the wall's top edge beside the post
// (walking back the wall stood up into the sky), and the post looked bent there. What the history holds two pixels beside the post, moved with the
// post, is compared with the same place moved with the background: the difference is what the background moved relative to the post in this frame,
// and the pixel gets it by its background share. Returned in the clipping's colour space. renew: the weight of this frame's colour where the background
// cannot be followed
vec3 BackgroundShift(vec2 prevUV, float nearW, float farthest, vec3 history, inout float renew)
{
    // A sample is on the nearest surface if its view distance is below limit; 1 / distance is linear in the depth (it does not depend on the place)
    float limit = 1.08 * nearW + 0.1;
    vec2 toInverse = vec2(2.0 * u_InvViewProj[2][3], u_InvViewProj[3][3] - u_InvViewProj[2][3]) * limit;
    // The farthest of the 3x3 is still on it: a slanted wall or the ground, most of the image (no edge, nothing to read)
    CQ_BRANCH if (abs(toInverse.x * farthest + toInverse.y) > 1.0)
        return vec3(0.0);
    int near = 0;        // one bit per 3x3 sample on the nearest surface
    float share = 0.0;   // its part of the pixel (the same filter as this frame's colour)
    vec2 side = vec2(0.0);
    vec2 o = vec2(-1.0);
    CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        vec2 uv = v_UV + o * u_Texel;
        CQ_BRANCH if (abs(toInverse.x * CQ_SCENE_DEPTH(texture(u_Depth, uv).r) + toInverse.y) > 1.0)
        {
            near |= 1 << k;
            share += u_FilterW[k].x;
            side += o;
        }
        o = o.x > 0.5 ? vec2(-1.0, o.y + 1.0) : vec2(o.x + 1.0, o.y);
    }
    // Away from the surface, across its edge; a surface one pixel wide through the middle: to its left / above it
    vec2 away = abs(side.x) >= abs(side.y) ? vec2(-sign(side.x), 0.0) : vec2(0.0, -sign(side.y));
    CQ_BRANCH if (side == vec2(0.0))
        away = (near & 138) == 130 ? vec2(-1.0, 0.0) : (near & 42) == 40 ? vec2(0.0, -1.0) : vec2(0.0);
    CQ_BRANCH if (near == 511 || away == vec2(0.0))
        return vec3(0.0);
    vec2 beside = 2.0 * away * u_Texel, along = away.yx * u_Texel;
    // The background's motion there: of its nearest sample, as everywhere else at an edge (the wall's top edge moves with the wall)
    vec3 d = vec3(CQ_SCENE_DEPTH(texture(u_Depth, v_UV + beside - along).r), CQ_SCENE_DEPTH(texture(u_Depth, v_UV + beside).r), CQ_SCENE_DEPTH(texture(u_Depth, v_UV + beside + along).r));
    bvec3 onNear = greaterThan(abs(toInverse.x * d + toInverse.y), vec3(1.0));
    d = mix(d, vec3(2.0), onNear);
    float backDepth = min(d.x, min(d.y, d.z));
    vec2 backUV = v_UV + beside + (d.y == backDepth ? vec2(0.0) : d.x == backDepth ? -along : along);
    vec4 w = u_InvViewProj * vec4(backUV * 2.0 - 1.0, backDepth * 2.0 - 1.0, 1.0);
    vec4 p = u_PrevViewProj * (w / w.w);
    CQ_BRANCH if (onNear.y || p.w <= 0.0)
        return vec3(0.0);
    vec2 backVelocity = (backUV - u_JitterUV) - (p.xy / p.w * 0.5 + 0.5);
    // Both places must have shown the background in the previous frame (the history's alpha: the nearest distance around them). Right beside a second near
    // edge (a target's board over its post) they did not: the wall's colour stayed there when the sky opened under the board, and moved along with the
    // post for half a second. Where an edge of the background is within four pixels, this frame's samples replace it in a few frames
    vec2 nearUV = prevUV + beside, moved = v_UV + beside - backVelocity;
    vec2 hs = vec2(textureSize(u_History, 0));
    CQ_BRANCH if (min(abs(texelFetch(u_History, ivec2(nearUV * hs), 0).a), abs(texelFetch(u_History, ivec2(moved * hs), 0).a)) < limit)
    {
        float here = texture(u_Current, v_UV + beside).g, contrast = 0.0;
        along *= 4.0;
        CQ_LOOP for (int k = 0; k < 2 * cqLoopOne; ++k)
        {
            backUV = v_UV + beside + along;
            along = -along;
            CQ_BRANCH if (abs(toInverse.x * CQ_SCENE_DEPTH(texture(u_Depth, backUV).r) + toInverse.y) <= 1.0)
            {
                float there = texture(u_Current, backUV).g;
                contrast = max(contrast, abs(there - here) / ((1.0 + there) * (1.0 + here)));
            }
        }
        renew = 0.2 * smoothstep(0.06, 0.12, contrast);
        return vec3(0.0);
    }
    // The surface's colour in this frame (w: the number of samples), in a loop of its own: added up in the first one it took the moving program over 128
    // vector registers on AMD (one wave per SIMD instead of two)
    vec4 surface = vec4(0.0);
    CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        CQ_BRANCH if ((near & (1 << k)) != 0)
            surface += vec4(texture(u_Current, v_UV + vec2(float(k % 3 - 1), float(k / 3 - 1)) * u_Texel).rgb, 1.0);
    vec3 withNear = RGBToYCoCg(Compress(max(texture(u_History, nearUV).rgb, vec3(0.0))));
    vec3 withBack = RGBToYCoCg(Compress(max(texture(u_History, moved).rgb, vec3(0.0))));
    // The background's share of the history: from its own colour, between the surface's and the old background's (what the clipping or new samples
    // already replaced is not taken out twice); where the two look alike, its share of this frame's samples
    vec3 span = RGBToYCoCg(Compress(max(surface.rgb / surface.w, vec3(0.0)))) - withNear;
    float contrast = dot(span, span);
    float held = 1.0 - clamp(dot(history - withNear, span) / max(contrast, 1e-8), 0.0, 1.0);
    float now = 1.0 - share / max(u_FilterWSum.x, 1e-4);
    vec3 shift = mix(now, held, smoothstep(0.03, 0.1, sqrt(contrast))) * (withBack - withNear);
    return any(isnan(shift)) ? vec3(0.0) : shift;
}

// The box of the 3x3's colours widened by the four pixels two away (the box covers both faces of a sky edge)
void WidenBox(inout vec3 lo, inout vec3 hi)
{
    CQ_LOOP for (int i = 0; i < 4 * cqLoopOne; ++i)
    {
        vec2 o = i == 0 ? vec2(2.0, 0.0) : i == 1 ? vec2(-2.0, 0.0) : i == 2 ? vec2(0.0, 2.0) : vec2(0.0, -2.0);
        vec3 raw = Compress(max(texture(u_Current, v_UV + o * u_Texel).rgb, vec3(0.0)));
        CQ_BRANCH if (any(isnan(raw)))
            raw = vec3(0.0);
        vec3 c = RGBToYCoCg(raw);
        lo = min(lo, c);
        hi = max(hi, c);
    }
}

#if !defined(CQ_TAA_QUIET) || defined(CQ_TAA_LIGHT)
// A lighting change (only in frames where the engine reports that a light's power changed, e.g. a muzzle flash): the
// history's 3x3 mean differs from this frame's 3x3 mean by more than the two neighbourhoods' own texture. In the single
// frame of the flash the dark line pixels were pulled to the new (lit) darkest value in the history, and when the light
// faded this faint line was not clipped and came back slowly with 0.95-0.98 weight (when firing the cube's lines were erased
// and then sharpened). If checked every frame while moving, the neighbourhood mean wobbled with the jitter at a thin gap /
// staircase / sky edge and blinked: so only in those frames
// Carries the history to this frame's light and returns whether the light changed here. particleSamples: the 3x3 samples a particle covers, one bit each
bool FollowLight(inout vec3 historyLin, ivec2 hn, ivec2 histSize, vec3 curLinSum, int particleSamples)
{
    bool lightChanged = false, particleNear = particleSamples != 0;
    float lightWeight = 0.0;
    bool lightUneven = false;   // the light change in the neighbourhood cannot be explained by a single ratio (a shadowed ground / lit face edge)
    vec3 histLinSum = vec3(0.0);
    vec3 histLin[9];
    CQ_LOOP for (int y = -1; y <= 1 * cqLoopOne; ++y)
    CQ_LOOP for (int x = -1; x <= 1 * cqLoopOne; ++x)
    {
        vec3 hs = max(texelFetch(u_History, clamp(hn + ivec2(x, y), ivec2(0), histSize - 1), 0).rgb, vec3(0.0));
        CQ_BRANCH if (any(isnan(hs)))
            hs = vec3(0.0);
        histLin[(y + 1) * 3 + (x + 1)] = hs;
        histLinSum += hs;
    }
    // The light ratio is measured from the lit surface of the neighbourhood (those above 80 % of the brightest sample): a thin dark
    // line may be in the neighbourhood this frame with the jitter and not in the history; the ratio of the 3x3 mean wobbled with it
    // and overlit the pixels beside the line, and when firing the lines in the circle lit by the flash stayed white-edged and the
    // ground speckled. The decision is continuous too (no threshold): a threshold turned on and off pixel by pixel in the ring where
    // the flash was weak
    float maxC = 0.0, maxH = 0.0;
    CQ_LOOP for (int i = 0; i < 9 * cqLoopOne; ++i)
    {
        CQ_BRANCH if ((particleSamples & (1 << i)) != 0)
            continue;
        maxC = max(maxC, Luminance(SampleLin(i)));
        maxH = max(maxH, Luminance(histLin[i]));
    }
    vec3 brightC = vec3(0.0), brightH = vec3(0.0);
    float nC = 0.0, nH = 0.0;
    CQ_LOOP for (int i = 0; i < 9 * cqLoopOne; ++i)
    {
        CQ_BRANCH if ((particleSamples & (1 << i)) != 0)
            continue;
        CQ_BRANCH if (Luminance(SampleLin(i)) >= 0.8 * maxC) { brightC += SampleLin(i); nC += 1.0; }
        CQ_BRANCH if (Luminance(histLin[i]) >= 0.8 * maxH) { brightH += histLin[i]; nH += 1.0; }
    }
    vec3 robustRatio = clamp((brightC / max(nC, 1.0) + 1e-4) / (brightH / max(nH, 1.0) + 1e-4), vec3(0.2), vec3(5.0));
    lightWeight = (nC > 0.0 && nH > 0.0) ? smoothstep(0.02, 0.06, abs(Luminance(robustRatio) - 1.0)) : 0.0;
    lightChanged = lightWeight > 0.5;
    // A neighbourhood at a sun shadow boundary (a cube's edge and its shadow): since the neighbourhood's own difference
    // is large, the threshold above did not see the light change; when the muzzle flash lit the ground in the shadow,
    // the edge kept the old shadow and became jagged
    bool shadowEdge = false;
    CQ_BRANCH if (u_HasShadowMask == 1)
    {
        // 3x3 + ±2 axis samples: a face pixel within 1 pixel of the edge too (whose 3x3 does not touch the shadow)
        // carried the old brightness for a frame when the flash faded and left a thin light line at the edge
        float shMin = 1.0, shMax = 0.0;
        CQ_LOOP for (int k = 0; k < 13 * cqLoopOne; ++k)
        {
            vec2 o = k < 9 ? vec2(k % 3 - 1, k / 3 - 1) : (k == 9 ? vec2(2.0, 0.0) : k == 10 ? vec2(-2.0, 0.0) : k == 11 ? vec2(0.0, 2.0) : vec2(0.0, -2.0));
            float sv = texture(u_GShadow, v_UV + o * u_Texel).r;
            shMin = min(shMin, sv);
            shMax = max(shMax, sv);
        }
        shadowEdge = shMax - shMin > 0.5;
    }
    float lumHist = Luminance(histLinSum), lumCur = Luminance(curLinSum);
    CQ_BRANCH if (shadowEdge && !particleNear && abs(lumCur - lumHist) > 0.05 * max(lumHist, 1e-4))
    {
        lightChanged = true;
        lightWeight = 1.0;
    }
    // The light changed: the history is not dropped, it is scaled to the new light (the channel-by-channel ratio of the linear
    // means of the two neighbourhoods). Since the light added to a surface is multiplied by the albedo, the face and the thin
    // dark line on it brighten by the same ratio: the lines and the anti-aliasing in the history are kept, and the brightness is
    // in the new light at once. The history used to be clipped tightly to this frame's neighbourhood and take 25 % weight: when
    // firing over a cube the corners became stair-stepped in the flash frame, the lines (those not sampled in this frame's
    // jitter) were erased, and they did not come back in the recoil motion right after either and stayed faint
    CQ_BRANCH if (lightWeight > 0.0)
    {
        // If the two sides of an edge brightened by different ratios (the flash lights the ground in the cube's shadow many
        // times more than the blue face), a single ratio left the old shadow in the edge pixel: dark teeth along the edge in
        // the flash frame. If the ratios of the left / right columns and the top / bottom rows differ a lot, the two surfaces
        // are carried to the new light separately: a per-channel linear mapping (least squares) from the history to this
        // frame in the 3x3. The history of an edge pixel is a mix of the two surfaces, and the mapping takes every face to
        // its own new colour while keeping the mix ratio (the edge stays soft, no old shadow stays)
        float rMin = 1e9, rMax = 0.0;
        vec3 sh = vec3(0.0), sc = vec3(0.0), shh = vec3(0.0), shc = vec3(0.0);
        CQ_LOOP for (int gi = 0; gi < 4 * cqLoopOne; ++gi)
        {
            float maxCs = 0.0, maxHs = 0.0;
            CQ_LOOP for (int k = -1; k <= 1 * cqLoopOne; ++k)
            {
                ivec2 o = gi == 0 ? ivec2(-1, k) : gi == 1 ? ivec2(1, k) : gi == 2 ? ivec2(k, -1) : ivec2(k, 1);
                vec3 cv = max(texture(u_Current, v_UV + vec2(o) * u_Texel).rgb, vec3(0.0));
                vec3 hv = max(texelFetch(u_History, clamp(hn + o, ivec2(0), histSize - 1), 0).rgb, vec3(0.0));
                maxCs = max(maxCs, any(isnan(cv)) ? 0.0 : Luminance(cv));
                maxHs = max(maxHs, any(isnan(hv)) ? 0.0 : Luminance(hv));
            }
            float r = (maxCs + 1e-4) / (maxHs + 1e-4);
            rMin = min(rMin, r);
            rMax = max(rMax, r);
        }
        lightUneven = (rMax > 1.6 * rMin || shadowEdge) && !particleNear;
        CQ_BRANCH if (lightUneven)
        {
            CQ_LOOP for (int y = -1; y <= 1 * cqLoopOne; ++y)
            CQ_LOOP for (int x = -1; x <= 1 * cqLoopOne; ++x)
            {
                vec3 cv = max(texture(u_Current, v_UV + vec2(x, y) * u_Texel).rgb, vec3(0.0));
                vec3 hv = max(texelFetch(u_History, clamp(hn + ivec2(x, y), ivec2(0), histSize - 1), 0).rgb, vec3(0.0));
                cv = any(isnan(cv)) ? vec3(0.0) : cv;
                hv = any(isnan(hv)) ? vec3(0.0) : hv;
                sh += hv;
                sc += cv;
                shh += hv * hv;
                shc += hv * cv;
            }
            vec3 varH = 9.0 * shh - sh * sh;
            vec3 slope = clamp((9.0 * shc - sh * sc) / max(varH, vec3(1e-8)), vec3(0.0), vec3(8.0));
            // The history is almost flat in the channel (the two faces are the same in that channel):
            // the mapping is meaningless, the ratio is used
            bvec3 flatCh = lessThan(varH, 81.0 * 1e-6 * max(sh * sh / 81.0, vec3(1e-6)));
            vec3 mapped = (sc - slope * sh) / 9.0 + slope * historyLin;
            historyLin = mix(historyLin, max(mix(mapped, historyLin * robustRatio, vec3(flatCh)), vec3(0.0)), lightWeight);
        }
        else
            historyLin *= mix(vec3(1.0), robustRatio, lightWeight);
    }
    return lightChanged;
}
#else
bool FollowLight(inout vec3 historyLin, ivec2 hn, ivec2 histSize, vec3 curLinSum, int particleSamples) { return false; }
#endif

// The spread of the nine colours is the difference of two sums that are almost the same in a smooth sky: only the last bits of the sums are left of it, and two
// programs that add up in another order get another spread (r.TAARegions 2 showed up to 0.7 % of the colour, none with this). The check of the two (CQ_TAA_CHECK)
// sums the distances from the middle pixel instead, there the last bits do not matter; the programs that draw do without the nine subtractions
#if defined(CQ_TAA_CHECK) && defined(CQ_TAA_STILL_SHORT)
vec3 g_Middle = vec3(0.0);
#define CQ_TAA_MIDDLE g_Middle
#else
#define CQ_TAA_MIDDLE 0.0
#endif

// A gap about as thin as a pixel (between two cubes) while the camera moves: one frame's jittered samples hit it, the next frame's miss it. The history was clipped to the frames that missed it, and
// kept short because what lies behind slides (HistoryKept): the gap went out and came back every few frames. ResolveGap keeps two things apart instead. The share of the pixel the gap takes
// belongs to the cubes: it is averaged over the frames along their motion (the coverage history's b; a: over how many frames). What lies behind gets a new colour only from the frames that
// see through the gap.
// The share in the history at a place: Catmull-Rom in five bilinear reads (plain bilinear ones spread it wider with every frame). -1: beside a moving object the same channels hold its stored
// sub-pixel offset (PackOffset, 1 and more): there is no share to read
float GapShareBefore(vec2 uv)
{
    vec2 size = vec2(textureSize(u_CoverageHistory, 0)), p = uv * size, c = floor(p - 0.5) + 0.5, f = p - c, t = 1.0 / size;
    vec2 a = f * (f * (1.0 - 0.5 * f) - 0.5), d = f * f * (0.5 * f - 0.5), m = 1.0 - a - d;
    vec2 mid = (c + f * (0.5 + f * (2.0 - 1.5 * f)) / m) * t, lo = (c - 1.0) * t, hi = (c + 2.0) * t;
    vec2 one = textureLod(u_CoverageHistory, mid, 0.0).gb;
    float mark = one.x, sum = one.y * m.x * m.y;
    one = textureLod(u_CoverageHistory, vec2(lo.x, mid.y), 0.0).gb; mark = max(mark, one.x); sum += one.y * a.x * m.y;
    one = textureLod(u_CoverageHistory, vec2(hi.x, mid.y), 0.0).gb; mark = max(mark, one.x); sum += one.y * d.x * m.y;
    one = textureLod(u_CoverageHistory, vec2(mid.x, lo.y), 0.0).gb; mark = max(mark, one.x); sum += one.y * m.x * a.y;
    one = textureLod(u_CoverageHistory, vec2(mid.x, hi.y), 0.0).gb; mark = max(mark, one.x); sum += one.y * m.x * d.y;
    return mark > 0.01 ? -1.0 : clamp(sum / (m.x * m.y + (a.x + d.x) * m.y + (a.y + d.y) * m.x), 0.0, 1.0);
}
// The share one frame later: this frame's (0: its samples missed the gap) into the average
vec2 GapKept(float share, float before, float age, float most)
{
    float frames = min(age, most), now = share + (before - share) * (frames / (frames + 1.0));
    return now < 0.01 ? vec2(0.0) : vec2(now, min(age + 1.0, 32.0));   // (no sample has seen through it for as long as the average reaches back: closed)
}
// (precise: the distances and their limits have to be the same to the last bit in every program made from this file. Rounded differently, a surface that lies on a limit was a gap in one of them and
// not in the other: one or two pixels a frame)
float GapW(float depth) { precise float w = u_ViewWTerms.x - u_ViewWTerms.y * (1.0 - depth); precise float away = 1.0 / max(abs(w), 1e-8); return away; }
float GapLimit(float w) { precise float limit = w * 1.02 + 0.02; return limit; }      // farther: behind the surface at w
float GapNearer(float w) { precise float limit = w / 1.02 - 0.02; return limit; }     // nearer: in front of it
bool GapSame(float w, float surfaceW) { precise float off = w - surfaceW, most = 0.02 * surfaceW + 0.02; return abs(off) < most; }
// The two sides of a gap wider than the 3x3: both nearer than what is seen here, and about as far away as each other. (Below a post, a target's board or a bridge the ground is nearer on one side and
// the post on the other: that was taken for a gap, and its record grew by a pixel in every frame as soon as the camera moved)
bool GapSides(float a, float b, float limit) { return max(a, b) < limit && GapSame(max(a, b), min(a, b)); }
// The distances at four places around the pixel, asked for at once. (One read after the other, each waiting for the one before, the few pixels in the gaps kept the whole pass waiting)
vec4 GapW4(vec2 a, vec2 b, vec2 c, vec2 d)
{
    vec4 depth = vec4(textureLod(u_Depth, v_UV + a * u_Texel, 0.0).r, textureLod(u_Depth, v_UV + b * u_Texel, 0.0).r, textureLod(u_Depth, v_UV + c * u_Texel, 0.0).r, textureLod(u_Depth, v_UV + d * u_Texel, 0.0).r);
    return vec4(GapW(CQ_SCENE_DEPTH(depth.x)), GapW(CQ_SCENE_DEPTH(depth.y)), GapW(CQ_SCENE_DEPTH(depth.z)), GapW(CQ_SCENE_DEPTH(depth.w)));
}
// Nothing but what lies behind or the side of a cube in the 3x3 (closestW), a nearer surface two to four pixels away on both sides: from close by the gap is wider than the 3x3. Without a record there (0) the average
// took the middle of the gap for closed as soon as the camera flew away again, and showed the gap at half its strength for the rest of the flight
bool GapWide(float closestW)
{
    vec4 side = vec4(1e9);   // the nearest one at the right, the left, above, below
    CQ_LOOP for (int k = 2; k < 5 * cqLoopOne; ++k)
        side = min(side, GapW4(vec2(float(k), 0.0), vec2(-float(k), 0.0), vec2(0.0, float(k)), vec2(0.0, -float(k))));
    float limit = GapNearer(closestW);
    return GapSides(side.x, side.y, limit) || GapSides(side.z, side.w, limit);
}
// The same for the moving camera, from the axis samples (AxisDepth) that belong to the surface in front (near), the pixel itself (middle) and whether anything lies behind in the 3x3 (behind):
// 1 a gap, 0 nothing seen, -1 what lies behind goes on at one side, -2 only corners see it
int GapBetween(int near, bool middle, bool behind)
{
    if (((near & 33) != 0 && (near & 18) != 0 && !(middle && (near & 3) == 3)) || ((near & 132) != 0 && (near & 72) != 0 && !(middle && (near & 12) == 12)))
        return 1;
    return !(middle && (near & 15) == 15) ? -1 : behind ? -2 : 0;
}
bvec4 GapSame4(vec4 w, float surfaceW) { return bvec4(GapSame(w.x, surfaceW), GapSame(w.y, surfaceW), GapSame(w.z, surfaceW), GapSame(w.w, surfaceW)); }
// Seen at one side (one and two pixels away) or at a corner only: does the surface in front begin again within six pixels? It does beside a wider gap and beside a slanting one. At an edge it
// does not, and the record of a gap ends there: it crept along the edges of a target's board (from one pixel to fourteen in fifteen frames) and drew its corner out into the sky
bool GapGoesOn(bool side, float surfaceW)
{
    CQ_LOOP for (int k = 0; k < 4 * cqLoopOne; ++k)
    {
        vec2 a = side ? ((k & 2) == 0 ? vec2(1.0, 0.0) : vec2(0.0, 1.0)) * ((k & 1) == 0 ? 1.0 : -1.0) : vec2((k & 1) == 0 ? 1.0 : -1.0, 0.0), b = side ? vec2(0.0) : vec2(0.0, (k & 2) == 0 ? 1.0 : -1.0);
        bvec4 near = GapSame4(GapW4(a + b, a * 2.0 + b, a * 3.0 + b, a * 4.0 + b), surfaceW);
        CQ_BRANCH if (near.x || (side && near.y))
            continue;
        CQ_BRANCH if (near.y || near.z || near.w)
            return true;
        near = GapSame4(GapW4(a * 5.0 + b, a * 6.0 + b, a + b * 2.0, a + b * 3.0), surfaceW);
        CQ_BRANCH if (near.x || near.y || (!side && (near.z || near.w)))
            return true;
        CQ_BRANCH if (!side)
        {
            near = GapSame4(GapW4(a + b * 4.0, a + b * 5.0, a + b * 6.0, a + b * 6.0), surfaceW);
            CQ_BRANCH if (near.x || near.y || near.z)
                return true;
        }
    }
    return false;
}
// How fast what lies behind a gap slides against it, in pixels a frame: a point three tenths of the distance behind the surface in front. From the camera's motion alone: taken from the surface a
// frame happens to see, the frames that see the floor counted for more than those that see the wall of the cube beside it, and the gap kept the light floor long after it was out of sight
float GapSlide(vec4 before)   // before: the surface's place in the previous frame (clip)
{
    vec4 behind = before * 1.3 - u_PrevViewProj * vec4(u_CameraPos, 1.0) * 0.3;
    return behind.w > 0.0 ? length((before.xy / before.w - behind.xy / behind.w) * 0.5 / u_Texel) : 0.0;
}
int LowestBit(int bits) { return int(log2(float(bits & -bits)) + 0.5); }   // (findLSB, which OpenGL ES 3.0 does not have; up to nine bits here)
// Which samples of the 3x3 lie behind the surface in front: bit k, the sample k
int SeenBehind(float nearW)
{
    int seen = 0;   // bit k: the sample k lies behind
    CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; k += 3)
    {
        vec3 depth = vec3(textureLod(u_Depth, SampleUV(k), 0.0).r, textureLod(u_Depth, SampleUV(k + 1), 0.0).r, textureLod(u_Depth, SampleUV(k + 2), 0.0).r);
        ivec3 isFar = ivec3(greaterThan(vec3(GapW(CQ_SCENE_DEPTH(depth.x)), GapW(CQ_SCENE_DEPTH(depth.y)), GapW(CQ_SCENE_DEPTH(depth.z))), vec3(GapLimit(nearW))));
        seen |= (isFar.x | (isFar.y << 1) | (isFar.z << 2)) << k;
    }
    return seen;
}
// Where the 3x3 looks through a gap or the history knows one. slide: GapSlide; raw: the history before any clipping. Changes this frame's colour, the history and its weight, and gives what to store
void ResolveGap(vec2 uv, int seen, float slide, vec3 raw, inout vec3 frame, inout vec3 history, inout float feedback, out vec3 store)
{
    // The four texels around the place, for the record's age and lean: without a row or column the place all but misses. Strafing, the picture does not move up or down at all: the place then lies on a
    // row's middle, and the last bit of its sum chose the row above or the one below, in one program so and in the other so
    vec2 place = uv * vec2(textureSize(u_CoverageHistory, 0)) - 0.5, nearest = floor(place + 0.5), off = place - nearest;
    ivec2 one = ivec2(nearest), last = textureSize(u_CoverageHistory, 0) - 1, to = ivec2(greaterThan(off, vec2(1.0 / 64.0))) - ivec2(lessThan(off, vec2(-1.0 / 64.0)));
    ivec2 other = clamp(one + to, ivec2(0), last);
    one = clamp(one, ivec2(0), last);
    vec2 c0 = texelFetch(u_CoverageHistory, one, 0).ga, c1 = texelFetch(u_CoverageHistory, ivec2(other.x, one.y), 0).ga;
    vec2 c2 = texelFetch(u_CoverageHistory, ivec2(one.x, other.y), 0).ga, c3 = texelFetch(u_CoverageHistory, other, 0).ga;
    vec4 g = vec4(c0.x, c1.x, c2.x, c3.x), a = vec4(c0.y, c1.y, c2.y, c3.y), record = vec4(lessThan(g, vec4(0.01)));   // (0.01 and more: a stored sub-pixel offset)
    g *= record;
    a *= record;
    float age = max(max(a.x, a.y), max(a.z, a.w)), leanHigh = max(max(max(g.x, g.y), max(g.z, g.w)), 0.0), leanLow = min(min(min(g.x, g.y), min(g.z, g.w)), 0.0);
    vec2 before = vec2(GapShareBefore(uv), age);
    store = vec3(0.0);
    CQ_BRANCH if (before.x < 0.0)
        return;
    // What this frame saw behind the gap, with the filter's weights; the rest of its colour is the surface in front
    vec4 behind = vec4(0.0);
    CQ_LOOP while (seen != 0)
    {
        // (two at a time)
        int k = LowestBit(seen);
        seen &= seen - 1;
        int n = seen != 0 ? LowestBit(seen) : k;
        vec3 one = SampleLin(k), two = SampleLin(n);
        one = Compress(one); two = Compress(two);
        behind += vec4(RGBToYCoCg(any(isnan(one)) ? vec3(0.0) : one), 1.0) * u_FilterW[k].y;
        CQ_BRANCH if (n != k)
            behind += vec4(RGBToYCoCg(any(isnan(two)) ? vec3(0.0) : two), 1.0) * u_FilterW[n].y;
        seen &= seen - 1;
    }
    behind /= max(u_FilterWSum.y, 1e-4);
    float share = behind.a;
    // The opening changes with the slide: the faster, the shorter its average. Where the gap has only just appeared the average means nothing yet, the pixel is resolved as any other (own 0)
    float most = clamp(12.0 / max(slide, 1e-3), 6.0, 16.0), own = clamp((before.y - 2.0) / 4.0, 0.0, 1.0);
    store = vec3(0.0, GapKept(share, before.x, before.y, most));
    float now = store.y;
    CQ_BRANCH if (now <= 0.0 || own <= 0.0)
        return;
    // (kept in the coverage history's g, far below the marks of a stored sub-pixel offset)
    float lean = (leanHigh + leanLow) * 500.0;
    vec3 plain = frame + (history - frame) * feedback;   // (sums written out: mix() is rounded differently from program to program, and the history adds it up)
    float kept = exp(-max(slide, 0.5) / 8.0);
    CQ_BRANCH if (share > 1e-3)
    {
        vec3 front = share < 0.98 ? (frame - behind.rgb) / (1.0 - share) : raw;
        frame = front + (behind.rgb / share - front) * now;
        history = raw;
        // kept is meant per frame, but only some frames see through the gap (the fewer they are, the further their share lies above the average): each stands for those between, too
        feedback = pow(kept, clamp(share / max(now, 1e-3), 1.0, 8.0));
        // Behind the gap the samples hit now the light floor, now a dark wall, and the average has to be a long one. But when the floor comes into sight for good, the frames differ from the
        // average in one direction only: the mean of their differences (lean) then stays near each one's own, and the average follows
        float change = clamp(frame.x - raw.x, -0.4, 0.4);
        lean = change + (lean - change) * 0.65;
        float along = change * lean > 0.0 ? abs(lean) / (abs(change) + 0.06) : 0.0;
        feedback = min(feedback, 1.0 - min(2.3 * max(along - 0.35, 0.0), 0.5));
    }
    else
    {
        history = raw;
        feedback = before.x > 1e-3 ? clamp(now / before.x, 0.0, 1.0) : 1.0;
    }
    store.x = lean * 0.002;
    // (in the frames between: some of both)
    CQ_BRANCH if (own < 1.0)
        frame = history = plain + (frame + (history - frame) * feedback - plain) * own;
}

void ResolveTAA()
{
#if !(defined(CQ_TAA_QUIET) && CQ_TAA_CAMERA_STILL)
    // As a minimum with 1 the compiler still knows the longest run: unrolled with the loop's exits, the reads stay one after the other
    cqLoopOne = min(textureSize(u_Depth, 0).x, 1);
#endif
    // The current colour: the 3x3 neighbourhood, weighted by the distance of each sample's unjittered
    // position to this pixel (a Blackman-Harris approximation, like Unreal TAA). A bilinear "uv + jitter"
    // sample changed the edge sharpness every frame, and high-contrast edges (wall / sky) flickered while
    // the camera turned.
    vec2 jitterPx = u_JitterUV / u_Texel;
    vec3 m1 = vec3(0.0), m2 = vec3(0.0);
    vec3 nmin = vec3(1e9), nmax = vec3(-1e9);
    vec3 currentSum = vec3(0.0);
    float weightSum = u_FilterWSum.x;
    vec3 curLinSum = vec3(0.0);   // the 3x3's linear (uncompressed) colour sum: to scale the history on a light change
    vec3 narrowSum = vec3(0.0);   // a narrow filter (when the camera has been still for a while: thin detail is sharper)
    float narrowCoverage = 0.0;   // 356: the geometry share with the narrow filter
    float narrowWeight = u_FilterWSum.y;
    float closestDepth = 1.0;
    vec2 closestUV = v_UV;
    float maxCurL = 0.0;       // the 3x3's brightest (compressed) luminance
    vec2 skyDir = vec2(0.0);   // the direction of the sky samples (the normal of the silhouette edge, pixels)
    float farDepth = 0.0;      // the 3x3's farthest sample (sky included): the shift of two surfaces relative to each other at an edge
    vec2 farUV = v_UV;
    bool movingNow = false;
    int movingWhy = 0;   // debug: 1 motion flag, 2 transparent rectangle, 3 previous coverage
    float movDepth = 1.0;   // the nearest of the motion-flagged (moving object) samples in the 3x3 (309: the contact edge)
    vec2 movUV = v_UV;
    // Is any of the 3x3 a moving object's sample (its flag)
    bool flagNear = false;
    CQ_BRANCH if (u_HasMotionFlag == 1)
        flagNear = MaxW3x3(u_GNormal, ivec2(v_UV * vec2(textureSize(u_GNormal, 0)))) >= 3.5;
    // One loop, not a loop in a loop: the compilers copy everything that is carried along (~35 values here) once per loop level
    vec2 o = vec2(-1.0);
    CQ_LOOP for (int tap = 0; tap < 9 * cqLoopOne; ++tap)
    {
        vec2 uv = v_UV + o * u_Texel;
        vec3 lin = max(texture(u_Current, uv).rgb, vec3(0.0));
        vec3 raw = Compress(lin);
        // (a NaN or infinite sample: its sum is not a number)
        CQ_BRANCH if (isnan(raw.r + raw.g + raw.b))
        {
            lin = vec3(0.0);
            raw = vec3(0.0);
        }
        curLinSum += lin;
        // While the camera is still the filter is narrow (the mean of 16 jitter frames already softens the edge; a wide filter
        // needlessly blurred thin detail like distant steps / cube gaps). While moving a Blackman-Harris approximation
        vec2 w = u_FilterW[tap];
        currentSum += raw * w.x;
        narrowSum += raw * w.y;
        vec3 c = RGBToYCoCg(raw);
        m1 += c - CQ_TAA_MIDDLE;
        m2 += (c - CQ_TAA_MIDDLE) * (c - CQ_TAA_MIDDLE);
        nmin = min(nmin, c);
        nmax = max(nmax, c);
        maxCurL = max(maxCurL, Luminance(raw));
        float dep = CQ_SCENE_DEPTH(texture(u_Depth, uv).r);
        narrowCoverage += dep < 0.99999 ? w.y : 0.0;
        CQ_BRANCH if (dep < closestDepth) { closestDepth = dep; closestUV = uv; }
        CQ_BRANCH if (dep > farDepth) { farDepth = dep; farUV = uv; }
        CQ_BRANCH if (dep >= 1.0)
            skyDir += o;
        CQ_BRANCH if (flagNear && texture(u_GNormal, uv).w >= 3.5)
        {
            movingNow = true;
            movingWhy = 1;
            CQ_BRANCH if (dep < movDepth)
            {
                movDepth = dep;
                movUV = uv;
            }
        }
        o = o.x > 0.5 ? vec2(-1.0, o.y + 1.0) : vec2(o.x + 1.0, o.y);
    }
    vec3 current = currentSum / max(weightSum, 1e-4);
    const float coverageNow = narrowCoverage / max(narrowWeight, 1e-4);
    CoverageOut = vec4(coverageNow, 0.0, 0.0, 0.0);
    // A ±2-pixel plus: the footprint of the sky edge (the colours of these four are read where they are needed: WidenBox)
    vec4 plus = vec4(CQ_SCENE_DEPTH(texture(u_Depth, v_UV + vec2(2.0, 0.0) * u_Texel).r), CQ_SCENE_DEPTH(texture(u_Depth, v_UV - vec2(2.0, 0.0) * u_Texel).r),
                     CQ_SCENE_DEPTH(texture(u_Depth, v_UV + vec2(0.0, 2.0) * u_Texel).r), CQ_SCENE_DEPTH(texture(u_Depth, v_UV - vec2(0.0, 2.0) * u_Texel).r));
    float plusDepth = min(min(plus.x, plus.y), min(plus.z, plus.w));   // the nearest depth of the four
    vec4 plusSky = step(vec4(1.0), plus);
    bool skyNear = farDepth >= 1.0 || max(max(plus.x, plus.y), max(plus.z, plus.w)) >= 1.0;
    skyDir += vec2(plusSky.x - plusSky.y, plusSky.z - plusSky.w);
    // Transparent object / particle rectangles (they do not write into the G-buffer)
    vec2 pad = u_Texel * 3.0;
    CQ_LOOP for (int i = 0; i < u_MovingCount && !movingNow; ++i)
    {
        vec4 r = u_MovingRects[i];
        CQ_BRANCH if (all(greaterThanEqual(v_UV, r.xy - pad)) && all(lessThanEqual(v_UV, r.zw + pad)))
        {
            movingNow = true;
            movingWhy = 2;
        }
    }
    // Particles (smoke, dust, sparks): they write no depth or motion flag and move every frame. The pixel they cover is decided below
    // (the history of the surface behind is kept; if there is no surface, like a moving object)
    // The coverage is the largest of the 3x3: this frame's colour is taken with the 3x3 filter, and a static pixel right next to a
    // bright particle / a flying bullet trail took a share of its light. That share went into the history and was kept at 0.96-0.985
    // weight, and when firing over a cube thin white dotted lines stayed on both sides of the trail for about a second; now the history
    // of those pixels is kept too
    float reactiveNow = 0.0;
    CQ_BRANCH if (u_HasReactive == 1)
    {
        ivec2 rsz = textureSize(u_Reactive, 0);
        ivec2 rc = clamp(ivec2(v_UV * vec2(rsz)), ivec2(0), rsz - 1);
        CQ_LOOP for (int i = 0; i < 9 * cqLoopOne; ++i)
            reactiveNow = max(reactiveNow, texelFetch(u_Reactive, clamp(rc + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), rsz - 1), 0).r);
    }
    // An opened area (the motion vector pass): this pixel is at a moving object's place in the previous frame. So when an object
    // moves for the first time the history at its old place (a plate lying on the ground, a teleported object) leaves no trail here
    // A sprite that newly appears / whose image changes (w = 3 in the velocity pass; a photo dropped from the Content Browser): the
    // history of these pixels belongs to another surface (the sky / ground behind). Tight clipping was not enough: the clipped
    // history stayed close to the photo's light tones and was kept at 96 % weight in the following frames, and the photo looked light
    // / faded for about a second. The history is dropped, its age starts from 1
    vec4 velocityHere = vec4(1e4, 1e4, 0.0, 0.0);   // this pixel's own texel of the motion vector pass
    CQ_BRANCH if (u_HasVelocity == 1)
    {
        ivec2 vsz = textureSize(u_Velocity, 0);
        velocityHere = texelFetch(u_Velocity, clamp(ivec2(v_UV * vec2(vsz)), ivec2(0), vsz - 1), 0);
    }
    bool replacedNow = velocityHere.w > 2.5;
    CQ_BRANCH if (velocityHere.w > 1.5 && !movingNow)
    {
        movingNow = true;
        movingWhy = 3;
    }
    // Where an object left (291 / 292): the pixel is now on a static surface (no object velocity) and it or its 3x3 neighbour was under
    // an object in the previous frame (w = 2 in the motion vector pass and no object there now: the place of a deleted / hidden object,
    // what is behind a dragged object). The history carries that object's colour: it is dropped completely, the age starts from 1. Only
    // the pixel's own texel used to be checked and the history was kept at 0.6 weight; in an edge or line pixel (the foot of the wall,
    // the edge of the wall top, the lines of the ground: two surfaces or a wide colour range in the 3x3) the clip box contained the
    // object's colour, so the colour stayed in the history and was kept at 98 % weight on the calm path in the following frames: the
    // lines faded as a trail for 1-1.5 seconds in the place of a cube deleted or dragged over the wall. One pixel outside the silhouette
    // (a history that took a share from the object with the 3x3 filter) was never marked, and the cube's outline stayed as a thin line.
    // The texels the object covers now and where its new position overlaps its old one (there is object velocity) do not count
    bool vacated = false;
    CQ_BRANCH if (u_HasVelocity == 1)
    {
        ivec2 vsz = textureSize(u_Velocity, 0);
        ivec2 vc = clamp(ivec2(v_UV * vec2(vsz)), ivec2(0), vsz - 1);
        CQ_BRANCH if (velocityHere.x >= 5000.0)
        {
            CQ_BRANCH if (MaxW3x3(u_Velocity, vc) > 1.5)
                CQ_LOOP for (int i = 0; i < 9 && !vacated; ++i)
                {
                    vec4 nv = texelFetch(u_Velocity, clamp(vc + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), vsz - 1), 0);
                    vacated = nv.w > 1.5 && nv.w < 2.5 && nv.x >= 5000.0;
                }
        }
    }
    // The history's alpha channel: the nearest view distance in the 3x3 (does not change with the jitter; the
    // same-surface test on the next frame), its sign is the motion flag (negative: a moving object was here this frame
    // -> where it left is tight on the next frame too)
    float closestW = ViewW(closestDepth);
    float outAlpha = (movingNow || reactiveNow > 0.003) ? -closestW : closestW;
    // 379: the sun shadow with the 3x3 mean: the thin shadow of a moving target's post on the ground came and went in a single sample with
    // the jitter; a single sample's change counted as "the shadow changed", the history was dropped every frame, and the line blinked. The
    // mean changes little with the jitter of a thin line and clearly with a shadow really coming / going
    float shadowNow = 1.0;
    CQ_BRANCH if (u_HasShadowMask == 1)
        shadowNow = ShadowMean();
    // State x: the motion share (0 static .. 1 fast / no history). The last pass smooths the staircase left on
    // fast-sliding edges with FXAA; a static image is not touched
    // State y: the sun shadow (0..0.99) + 2 x the history age (the number of frames in the history, 1..16). A pixel
    // without history: age 1
    StateOut = vec4(1.0, min(shadowNow, 0.99) + 2.0, 0.0, 0.0);
    CQ_BRANCH if (u_HistoryValid == 0)
    {
        FragColor = vec4(Expand(current), outAlpha);
        DisplayOut = WithTranslucency(FragColor);
        DebugOut = DebugColor(current, vec3(1.0), 1.0);
        return;
    }
    // Reprojection. If a sky pixel has geometry in its neighbourhood there are two candidates: its own motion (the
    // sky at infinity does not slide while walking; taking the wall's motion moved the sky's lower strip with the
    // wall) and the motion of the nearest depth (the wall) (while jumping the wall's top edge slides vertically; an
    // edge pixel is sometimes wall and sometimes sky with the jitter, and with its own motion it took the old edge
    // from the wrong place and became stair-stepped). The history that fits the current neighbourhood better is
    // chosen.
    vec3 boxMean = m1 / 9.0;
    vec3 boxSigma = sqrt(max(m2 / 9.0 - boxMean * boxMean, vec3(0.0)));
    boxMean += CQ_TAA_MIDDLE;
    float centerDepth = CQ_SCENE_DEPTH(texture(u_Depth, v_UV).r);
    vec2 velocity;
    vec4 prevClip;
    // The view direction rotation (radians / frame): the angle the direction from the surface point to the camera turned this
    // frame. ~0 while turning in place and walking straight ahead; as much as the orbit speed while the camera turns around an
    // object (orbit in the Viewport) (30°/s at 60 FPS: 0.009)
    float viewTurn = 0.0;
    {
        vec4 world = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
        world /= world.w;
        prevClip = u_PrevViewProj * world;
        CQ_BRANCH if (closestDepth < 1.0 && u_CameraStill == 0)
            viewTurn = length(cross(normalize(world.xyz - u_CameraPos), normalize(world.xyz - u_PrevCameraPos)));
        // closestUV is the position in the jittered drawing: its unjittered position (closestUV - u_JitterUV) is
        // compared with the previous frame's unjittered position (otherwise the history slides by a subpixel every
        // frame even while the camera is still)
        velocity = (closestUV - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
        // A camera that stands still sees the point at the same distance as before. Through the two matrices it came back up to a ten-thousandth nearer or
        // farther: a history whose distance lies on the limit of the decisions below was taken in one program and not in the other (Include/TAAStillShort.glsl)
        if (u_CameraStill == 1)
            prevClip.w = closestW;
        // 374 / 399: the motion of the point at THIS pixel (its unjittered centre, at the nearest depth), not of the nearest sample's point a
        // pixel away. Walking toward a wall the image expands: the wall top's edge pixel took the motion of the wall point a row below it, a
        // little slower, and the edge's history was carried a little short every frame; accumulated, the edge lagged ~0.14 pixels behind the
        // real one and its top row of the wall showed lighter, a dashed white line along the wall's top while approaching it (the user's 374 /
        // 400; the wall top's roughness, 399)
        CQ_BRANCH if (closestDepth < 1.0)
        {
            // Liste 6 item 6: with the depth its surface has at this pixel. On a face receding from the camera the nearest sample is up to a pixel
            // closer (about 1 % on the side faces of the pyramid's cubes at 12 m), so the motion came out as much too large in every frame, and
            // accumulated the face's silhouette ran ~0.5 pixels ahead of the real one: strafing in front of the pyramid the cubes' far side
            // edges and top edges showed the sky through them as a light, wavy line (still it matched SSAA). The nearest sample's plane is
            // continued to this pixel
            float ownDepth = closestDepth;
            CQ_BRANCH if (u_CameraStill == 0)
            {
                vec2 rel = (v_UV + u_JitterUV - closestUV) / u_Texel;
                ownDepth += DepthSlope(closestUV, closestDepth, vec2(u_Texel.x, 0.0), rel.x) * rel.x + DepthSlope(closestUV, closestDepth, vec2(0.0, u_Texel.y), rel.y) * rel.y;
                ownDepth = clamp(ownDepth, 0.0, 0.9999999);
            }
            vec4 own = u_InvViewProj * vec4((v_UV + u_JitterUV) * 2.0 - 1.0, ownDepth * 2.0 - 1.0, 1.0);
            vec4 ownPrev = u_PrevViewProj * (own / own.w);
            CQ_BRANCH if (ownPrev.w > 0.0)
                velocity = v_UV - (ownPrev.xy / ownPrev.w * 0.5 + 0.5);
        }
        // If the camera does not move, the motion of a static surface is exactly zero: the reprojection from depth
        // produced a subpixel "motion" on distant surfaces from floating-point error, the pixel did not count as static,
        // the history did not accumulate, and distant edges (the wall top, the gaps between cubes) blinked with the
        // jitter cycle (most in the Viewport, where everything is far away)
        CQ_BRANCH if (u_CameraStill == 1)
            velocity = vec2(0.0);
    }
    // The object's own motion (the motion vector pass): a camera-attached weapon / hands, a falling cube, a lifting target take their
    // history by their own motion, not the camera motion
    // 309: the contact edge of a moving object (the bottom edge of a cube dragged on the ground): the 3x3's nearest sample is the static
    // ground in front of it, the cube only a few centimetres behind it. The edge belongs to the cube and slides with the cube; the history
    // taken with the ground's (static) motion was at the edge's old place, the pixel was clipped tightly and was left with only a single
    // jittered sample every frame, and the bottom edge of the dragged cube looked stair-stepped. If the object moving with an exact velocity
    // is behind the nearest static sample by the contact margin (it does not pass behind the static object in front of it) the edge's
    // history is taken with the object's motion
    bool contactEdge = false;
    CQ_BRANCH if (u_HasVelocity == 1 && movDepth < 1.0 && closestDepth < movDepth)
    {
        ivec2 vsz = textureSize(u_Velocity, 0);
        vec4 sv = texelFetch(u_Velocity, clamp(ivec2(closestUV * vec2(vsz)), ivec2(0), vsz - 1), 0);
        vec4 mv = texelFetch(u_Velocity, clamp(ivec2(movUV * vec2(vsz)), ivec2(0), vsz - 1), 0);
        float wS = ViewW(closestDepth);
        CQ_BRANCH if (sv.x >= 5000.0 && mv.x < 5000.0 && mv.z > 0.75 && ViewW(movDepth) - wS < 0.03 * wS + 0.05)
        {
            closestUV = movUV;
            closestDepth = movDepth;
            contactEdge = true;
        }
    }
    vec4 objectVelocity = vec4(1e4);
    CQ_BRANCH if (u_HasVelocity == 1)
        objectVelocity = texelFetch(u_Velocity, clamp(ivec2(closestUV * vec2(textureSize(u_Velocity, 0))), ivec2(0), textureSize(u_Velocity, 0) - 1), 0);
    bool hasObjectVelocity = objectVelocity.x < 5000.0;
    // 309: the pixel tracks the edge of a moving object (the history is taken with the object's exact motion, from the edge's previous
    // place): the previous coverage mark in the 3x3 belongs to the same object, the history is not dropped. The edge strip left behind a
    // dragged cube used to be reset every frame and left with a single jittered sample (a stair-stepped back edge). There is no object
    // velocity at the place of a deleted / hidden object: dropped
    CQ_BRANCH if (hasObjectVelocity && objectVelocity.z > 0.75)
        vacated = false;
    CQ_BRANCH if (hasObjectVelocity)
    {
        velocity = objectVelocity.xy;
        prevClip = vec4(0.0, 0.0, 0.0, ViewW(closestDepth));   // the previous distance is approximately the current one
        viewTurn = 0.0;   // an object tracked with its own motion (a camera-attached weapon: turns with the camera)
    }
    CQ_BRANCH if (centerDepth >= 1.0)
    {
        vec4 skyWorld = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, 1.0, 1.0);
        skyWorld /= skyWorld.w;
        vec4 skyClip = u_PrevViewProj * skyWorld;
        vec2 skyVelocity = u_CameraStill == 1 ? vec2(0.0) : (v_UV - u_JitterUV) - (skyClip.xy / skyClip.w * 0.5 + 0.5);
        // Without geometry in the neighbourhood, the sky's own motion (the sky at infinity does not slide while walking).
        // With geometry (an edge) the motion of the nearest depth: even if an edge pixel is sky in some frames and wall in
        // others with the jitter, it always takes the same history; a per-pixel choice made 1-2 pixel notches on the edge
        // while jumping fast at the foot of the wall
        bool useSky = closestDepth >= 1.0;
        CQ_BRANCH if (useSky)
        {
            velocity = skyVelocity;
            prevClip = skyClip;
            closestDepth = 1.0;
        }
    }
    // Is the pixel's own point in the (widened) shadow volume of a moving object: penumbra included
    bool nearMovingShadow = false;
    // Liste 6 item 4: the edge of a slowly sliding object's shadow on a static surface (the user's image 143: the shadows of the target posts
    // under the bridge). The shadow slides by a fraction of a pixel a frame and is 1-2 pixels tall; its history was looked for at the pixel's own
    // place, the shadow there had "changed" in most frames, the history was dropped and the raw jittered frame showed: the shadow
    // came and went in pieces. The object only slid, so where its shadow's edge was in the previous frame is known: the surface point's place
    // moved back along the surface by the shadow's own shift
    bool shadowCarried = false;
    CQ_BRANCH if (u_HasShadowMask == 1 && u_ShadowBoxCount > 0 && centerDepth < 1.0)
    {
        vec4 wp = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        wp /= wp.w;
        vec2 shift;
        nearMovingShadow = InMovingShadow(wp.xyz, shift);
        CQ_BRANCH if (nearMovingShadow && length(shift) < u_SlideLimit * ViewW(centerDepth) && u_HasMotionFlag == 1 && !hasObjectVelocity && !movingNow && !vacated)
        {
            vec3 n = OctDecode(texture(u_GNormal, v_UV).xy);
            vec3 slid = vec3(shift.x, 0.0, shift.y);
            float facing = dot(u_TowardSun, n);
            CQ_BRANCH if (facing > 0.1)
            {
                vec4 sNow = u_PrevViewProj * wp;
                vec4 sBefore = u_PrevViewProj * vec4(wp.xyz - slid + u_TowardSun * (dot(slid, n) / facing), 1.0);
                vec2 step = (sNow.xy / sNow.w - sBefore.xy / sBefore.w) * 0.5;
                float stepPx = length(step / u_Texel);
                CQ_BRANCH if (sBefore.w > 0.0 && stepPx > 0.01 && stepPx < 0.5)
                {
                    float before = texelFetch(u_State, clamp(ivec2((v_UV - velocity - step) * vec2(textureSize(u_State, 0))), ivec2(0), textureSize(u_State, 0) - 1), 0).y;
                    before -= 2.0 * floor(max(before, 0.0) * 0.5 + 1e-3);
                    // A lit pixel's 0.99 comes back as 0.969 from the half float with an age of 16 in it (AMD rounds it down): 0.97 as the limit took
                    // the whole sunny floor in the box for the shadow's edge, and its texture slid with the shadow
                    shadowCarried = (shadowNow > 0.02 && shadowNow < 0.98) || (before > 0.02 && before < 0.95);
                    CQ_BRANCH if (shadowCarried)
                        velocity += step;
                }
            }
        }
    }
    vec2 prevUV = v_UV - velocity;
    // Sub-pixel offset history: an object moving slower than half a pixel a frame (a target's post sliding, the arms' idle sway). Its
    // history used to be resampled (Lanczos-3) at a fractional position every frame, and with the long accumulation of a slow pixel the
    // repeated resampling spread a thin post over 2-3 pixels; in the frames the jitter missed the post in the whole image (it is thinner
    // than a pixel) its pixels went the static way and the history stayed behind. The post faded to ~40 % of SSAA's darkness. Now the
    // history pixel keeps its content where it is and remembers its sub-pixel offset and the object's motion (the coverage target's g / b:
    // x / y packed, a: frames left, 4 more for a shadow): the content moves by whole pixels only when the offset passes half a pixel (copied, not resampled),
    // and this frame's samples are filtered at the content's place. In a frame without a sample of the object (the jitter missed a post
    // thinner than a pixel in the whole image: up to 3 frames after the last sample; the object moves under half a pixel a frame, so it is
    // still in this pixel's neighbourhood) the motion goes on with the stored one and the history is not clipped (a larger object that
    // moved away leaves at most 3 such frames). The shown image samples the history once at the pixel's own place (DisplayOut)
    vec2 offsetPrev = vec2(0.0), offsetVelPrev = vec2(0.0);
    float offsetLeft = 0.0;
    ivec2 ofsSize = textureSize(u_CoverageHistory, 0);
    ivec2 ofsP0 = clamp(ivec2(prevUV * vec2(ofsSize)), ivec2(0), ofsSize - 1);
    bool ofsOwn = false;
    bool ofsNear = false;   // a mark on the pixel's own texel or on one of its four neighbours (two gathers hold all five)
    // The plain still program: the place in the previous frame is the pixel itself and TAARegions.cqsh found no mark around it. With a moving camera
    // the place lies outside the region, so that program keeps looking
#if !(defined(CQ_TAA_REGION) && CQ_TAA_REGION == 0)
    CQ_BRANCH if (u_HasCoverageHistory == 1)
    {
        vec4 ga = textureGather(u_CoverageHistory, vec2(ofsP0) / vec2(ofsSize), 1), gb = textureGather(u_CoverageHistory, vec2(ofsP0 + 1) / vec2(ofsSize), 1);
        ga = max(ga, gb);
        ofsNear = max(max(ga.x, ga.y), max(ga.z, ga.w)) > 0.5;
    }
#endif
    CQ_BRANCH if (ofsNear)
    {
        vec4 ofs = texelFetch(u_CoverageHistory, ofsP0, 0);
        ofsOwn = ofs.g > 0.5;
        CQ_BRANCH if (!ofsOwn)
        {
            // A pixel joining the band takes the offset of a marked neighbour (the band's pixels keep the same offset, so content copied
            // from a neighbour lands where its offset says)
            CQ_LOOP for (int k = 0; k < 4 && !(ofs.g > 0.5); ++k)
                ofs = texelFetch(u_CoverageHistory, clamp(ofsP0 + (k == 0 ? ivec2(-1, 0) : k == 1 ? ivec2(1, 0) : k == 2 ? ivec2(0, -1) : ivec2(0, 1)), ivec2(0), ofsSize - 1), 0);
        }
        CQ_BRANCH if (ofs.g > 0.5)
        {
            vec2 ux = UnpackOffset(ofs.g), uy = UnpackOffset(ofs.b);
            offsetPrev = vec2(ux.x, uy.x);
            offsetVelPrev = vec2(ux.y, uy.y);
            offsetLeft = ofsOwn ? ofs.a : 0.0;
        }
    }
    vec2 bandVel = vec2(0.0);
    bool offsetBand = false, offsetMissed = false;
    float bandLeft = 0.0;
    // (Not in the first frame after a resize: the coverage history is still at the old size)
    CQ_BRANCH if (u_HistoryValid == 1 && u_HasCoverageHistory == 1 && u_HistoryCarry == 0 && ((hasObjectVelocity && objectVelocity.z > 0.75) || shadowCarried)
        && length(velocity / u_Texel) < 0.5)
    {
        offsetBand = true;
        bandVel = velocity / u_Texel;
        // A shadow's mark is 4 higher: whether it still slides is known in every frame from its object's box, so it does not go on by itself in the
        // branch below (the shadow of an object that had just stopped was moved on for three frames, and its edge took over a second to settle)
        bandLeft = shadowCarried ? 7.0 : 3.0;
        // The jittered samples of this frame all missed the thin shadow: as for a missed post below, the kept content is not clipped to them
        CQ_BRANCH if (shadowCarried && shadowNow >= 0.98 && offsetLeft > 4.5)
        {
            offsetMissed = true;
            bandLeft = offsetLeft - 1.0;
        }
    }
    else CQ_BRANCH if (u_HistoryValid == 1 && u_HistoryCarry == 0 && !hasObjectVelocity && offsetLeft > 0.5 && offsetLeft < 3.5 && length(velocity / u_Texel) < 0.5 && closestDepth < 1.0)
    {
        offsetBand = true;
        offsetMissed = true;
        bandVel = offsetVelPrev;
        bandLeft = offsetLeft - 1.0;
        velocity = bandVel * u_Texel;
    }
    vec2 storeOffset = vec2(0.0);
    CQ_BRANCH if (offsetBand)
    {
        // The source texel s whose content is now within half a pixel of this one: s + its offset + the motion; the offset is read again at
        // the source (one refinement)
        ivec2 me = ivec2(gl_FragCoord.xy);
        vec2 k = floor(bandVel + offsetPrev + 0.5);
        ivec2 src = clamp(me - ivec2(k), ivec2(0), ofsSize - 1);
        vec4 so = texelFetch(u_CoverageHistory, src, 0);
        vec2 srcOffset = so.g > 0.5 ? vec2(UnpackOffset(so.g).x, UnpackOffset(so.b).x) : vec2(0.0);
        vec2 k2 = floor(bandVel + srcOffset + 0.5);
        CQ_BRANCH if (any(notEqual(k2, k)))
        {
            k = k2;
            src = clamp(me - ivec2(k), ivec2(0), ofsSize - 1);
            so = texelFetch(u_CoverageHistory, src, 0);
            srcOffset = so.g > 0.5 ? vec2(UnpackOffset(so.g).x, UnpackOffset(so.b).x) : vec2(0.0);
        }
        storeOffset = clamp(bandVel + srcOffset - k, vec2(-0.5), vec2(0.5));
        prevUV = (vec2(src) + 0.5) / vec2(ofsSize);
        CoverageOut.gba = vec3(PackOffset(storeOffset.x, bandVel.x), PackOffset(storeOffset.y, bandVel.y), bandLeft);
    }
    else CQ_BRANCH if (ofsNear)
    {
        // Leaving the band: the content is resampled once at its place
        vec4 own = texelFetch(u_CoverageHistory, ofsP0, 0);
        CQ_BRANCH if (own.g > 0.5)
            prevUV -= vec2(UnpackOffset(own.g).x, UnpackOffset(own.b).x) * u_Texel;
    }
    vec3 currentAtOffset = vec3(0.0);
    CQ_BRANCH if (offsetBand)
    {
        vec3 ns = vec3(0.0);
        float nw = 0.0;
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            vec2 d = vec2(k % 3 - 1, k / 3 - 1) - jitterPx - storeOffset;
            float wn = exp(-4.5 * dot(d, d));
            ns += Compress(SampleLin(k)) * wn;
            nw += wn;
        }
        currentAtOffset = ns / max(nw, 1e-4);
    }
    CQ_BRANCH if (prevClip.w <= 0.0 || any(lessThan(prevUV, vec2(0.0))) || any(greaterThan(prevUV, vec2(1.0))))
    {
        FragColor = vec4(Expand(current), outAlpha);
        DisplayOut = WithTranslucency(FragColor);
        DebugOut = DebugColor(current, vec3(1.0), 1.0);
        return;
    }
    // The 4 neighbouring texels of the previous frame at that point: the motion flag (any of them) and the
    // stored nearest distance
    ivec2 histSize = textureSize(u_History, 0);
    vec2 hp = prevUV * vec2(histSize) - 0.5;
    ivec2 h0 = clamp(ivec2(floor(hp)), ivec2(0), histSize - 1);
    ivec2 h1 = clamp(h0 + ivec2(1), ivec2(0), histSize - 1);
    vec4 corners = textureGather(u_History, (floor(hp) + 1.0) / vec2(histSize), 3);   // the four texels in one read (clamped at the edge)
    float a00 = corners.w, a10 = corners.z, a01 = corners.x, a11 = corners.y;
    bool movedBefore = min(min(a00, a10), min(a01, a11)) < 0.0;
    ivec2 hn = clamp(ivec2(floor(prevUV * vec2(histSize))), ivec2(0), histSize - 1);
    float storedW = abs(hn.y == h0.y ? (hn.x == h0.x ? a00 : a10) : (hn.x == h0.x ? a01 : a11));   // the nearest of them
    float fpMaxW = max(max(abs(a00), abs(a10)), max(abs(a01), abs(a11)));   // the farthest of them
    bool sameSurface = closestDepth < 1.0 && abs(storedW - prevClip.w) < 0.03 * prevClip.w + 0.02;
    // A pixel smoke / sparks pass over: the surface behind did not change, its history is kept (no smoke is written into the history,
    // the state counters stay as they are), the smoke is added only to the shown image. The pixel used to be reset like a moving object:
    // after the smoke passed the ground lines stayed broken and light for 1-2 seconds, and the round trail of the smoke and sparks
    // looked pixelated. If there is no valid surface behind (the sky, a newly opened area) the old behaviour: so the smoke does not stay
    // in the history like a standing surface. The few frames of the muzzle flash are not written into the history either: the history
    // used to be raised with the flash and lowered when the flash faded; the ratio error in both directions left the ground lines
    // white-edged, speckled and faded for 1-2 seconds when firing
    bool freezeHistory = false;
    bool skyFreeze = false;           // a pixel seeing the sky (the sky or an edge against the sky) was kept under smoke / a flash
    bool healed = false;              // the history was repaired from an unmarked neighbouring texel on the same surface
    vec3 healColor = vec3(0.0);       // the colour of the repair's source texel (linear)
    float healStateW = 0.0;
    bool healSelf = false;            // the source pixel's own texel (the state counters are kept)
    // In a pixel an object left the history is not frozen (the frozen history is the object's colour; a trail would stay
    // when a flash / smoke passes)
    CQ_BRANCH if (!movingNow && !vacated && (reactiveNow > 0.003 || u_LightingFreeze == 1))
    {
        freezeHistory = sameSurface && !movedBefore;
        // A pixel seeing the sky (sky in the 3x3: the sky itself or an edge against the sky): if its history belongs to the sky or the
        // edge's surface and the shift (parallax) between the edge and what is behind it is less than half a pixel (a camera rotation:
        // recoil, aiming) the history is kept and no mark is left. Since smoke over the sky could not be frozen, it used to count as
        // moving and leave a mark, the mark spread frame by frame to the cubes' edges against the sky, and the flash light and smoke went
        // into the history of those edges: after a lot of firing whitish lines and jagged corners stayed on the top and left edges of the
        // upper cubes. While walking (large parallax) the old behaviour: the opened background is not frozen with the old edge colour
        CQ_BRANCH if (!freezeHistory && farDepth >= 1.0)
        {
            bool skyHistory = storedW > 0.5 * ViewW(1.0);
            float parallaxEdge = 0.0;
            CQ_BRANCH if (closestDepth < 1.0)
            {
                vec4 qa = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
                vec4 qb = u_InvViewProj * vec4(farUV * 2.0 - 1.0, farDepth * 2.0 - 1.0, 1.0);
                vec4 pa = u_PrevViewProj * (qa / qa.w);
                vec4 pb = u_PrevViewProj * (qb / qb.w);
                parallaxEdge = length(((closestUV - (pa.xy / pa.w * 0.5 + 0.5)) - (farUV - (pb.xy / pb.w * 0.5 + 0.5))) / u_Texel);
            }
            skyFreeze = closestDepth >= 1.0 ? skyHistory : ((sameSurface || skyHistory) && parallaxEdge < 0.5);
            freezeHistory = skyFreeze;
        }
        // An inner pixel under smoke whose history cannot be used (a motion mark in the 2x2 footprint: the weapon's edge, a cube's edge
        // when the camera moves) used to count as moving and mark itself too: the mark spread by a pixel every frame while the smoke
        // lasted, the smoke was written into the history in that region, and the region showed as a sharp-edged light patch around the
        // front sight and along the cube's edge. Now the nearest unmarked and settled (age >= 2) history texel of the same surface in the
        // 3x3 is used, and the mark does not spread. The age of a pixel repaired from a neighbouring texel drops to 1: it does not become a
        // source for another pixel (the colour does not drag across the surface), and it renews in a few frames when the smoke clears; the
        // history of a pixel whose own texel is used is its own anyway, its age is kept. An edge pixel (two surfaces in the 3x3: the cube's
        // edge, around the weapon) is not repaired: when the flat colour of the inner surface was copied to the edge the anti-aliasing went
        // away and the cube's edge looked stair-stepped for a few frames. Without a suitable texel the old behaviour
        CQ_BRANCH if (!freezeHistory && reactiveNow > 0.003 && closestDepth < 1.0 && farDepth < 1.0
            && ViewW(farDepth) < closestW * 1.05 + 0.05)
        {
            float tol = 0.03 * prevClip.w + 0.02;
            vec2 hpos = prevUV * vec2(histSize);
            float bestD = 1e9;
            CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
            {
                ivec2 t = clamp(hn + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), histSize - 1);
                vec4 tv = texelFetch(u_History, t, 0);
                CQ_BRANCH if (tv.a <= 0.0 || abs(tv.a - prevClip.w) >= tol)
                    continue;
                vec4 ts = texelFetch(u_State, t, 0);
                CQ_BRANCH if (floor(max(ts.y, 0.0) * 0.5 + 1e-3) < 2.0)
                    continue;
                vec2 dv = vec2(t) + 0.5 - hpos;
                CQ_BRANCH if (dot(dv, dv) < bestD)
                {
                    bestD = dot(dv, dv);
                    healColor = max(tv.rgb, vec3(0.0));
                    healStateW = ts.w;
                    healSelf = all(equal(t, hn));
                }
            }
            healed = bestD < 1e8;
            freezeHistory = healed;
        }
        CQ_BRANCH if (freezeHistory)
            outAlpha = closestW;
        else CQ_BRANCH if (reactiveNow > 0.003)
        {
            movingNow = true;
            movingWhy = 4;
        }
    }
    // An opened area: the nearest surface in the history differs clearly from the one in this pixel AND this pixel's 3x3 is a single
    // surface (not an edge: at an edge the nearest depth is the front surface in one frame and the back surface in the next with the
    // jitter, which is not a disocclusion)
    // If the camera is still and there is no moving object here it does not count as a disocclusion: in subpixel thin detail (a
    // distant leaf, a window edge) the 3x3 is a single surface in some frames of the jitter, and the stored depth is from the front
    // surface; the history was dropped every time and the leaf blinked. The old place of a deleted / hidden object is marked in the
    // motion vector pass (movingNow), the history is still dropped there
    bool disoccluded = (u_CameraStill == 0 || hasObjectVelocity || movingNow || movedBefore)
                       && closestDepth < 1.0 && farDepth < 1.0 && abs(storedW - prevClip.w) > 0.06 * prevClip.w + 0.04
                       && ViewW(farDepth) < ViewW(closestDepth) * 1.05 + 0.05;
    // The sky opened: the whole 3x3 is now sky, and there was a surface here in the history (the object in front was deleted /
    // hidden / lifted). Sky pixels were outside the disocclusion check: in an empty scene when a cube was deleted its old image
    // faded like a ghost for seconds
    // Only if the whole 3x3 of the history is surface: a thin branch / leaf against the sky disappears from the 3x3 in some
    // frames of the jitter, and its history contains sky too; if the history were dropped there the leaf would blink
    bool skyRevealed = false;
    CQ_BRANCH if (closestDepth >= 1.0 && u_HistoryValid == 1 && storedW > 0.0 && storedW < 0.5 * closestW)   // (the middle one of the nine, already read)
    {
        int surfaces = 0;
        CQ_LOOP for (int y = -1; y <= 1 * cqLoopOne; ++y)
        CQ_LOOP for (int x = -1; x <= 1 * cqLoopOne; ++x)
        {
            float w = abs(texelFetch(u_History, clamp(hn + ivec2(x, y), ivec2(0), histSize - 1), 0).a);
            CQ_BRANCH if (w > 0.0 && w < 0.5 * closestW) ++surfaces;
        }
        skyRevealed = surfaces == 9;
    }
    g_SkyEdge = skyNear && closestDepth < 1.0 ? 1.0 : 0.0;
    // A still camera and a surface that did not move: the history of the pixel itself, read as it is (the coordinate's rounding, up to 0.0002 pixels at the
    // right edge of a wide image, sent some columns through the 36 samples). In the plain still program nothing moves: the filter is not in it
#if defined(CQ_TAA_REGION) && CQ_TAA_REGION == 0
    vec3 historyLin = max(texelFetch(u_History, hn, 0).rgb, vec3(0.0));
#else
    vec3 historyLin;
    CQ_BRANCH if (u_CameraStill == 1 && u_HistoryCarry == 0 && prevUV == v_UV)
        historyLin = max(texelFetch(u_History, hn, 0).rgb, vec3(0.0));
    else
        historyLin = SampleHistory(prevUV);
#endif
    // 367: distance fog grows with the camera's distance (Lighting.glsl CQ_ApplyFog: mix(colour, fog, f)); the history carries the previous
    // camera's fog amount. Flying back, the fog over the pyramid's faces grew every frame and the history lagged behind: the faces were
    // ~2 levels darker while moving and brightened after stopping. The history of the surface point gets this frame's fog amount
    CQ_BRANCH if (u_CameraStill == 0 && closestDepth < 1.0 && CQ_Frame.FogColor.a > 0.5)
    {
        vec4 fogWorld = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
        fogWorld /= fogWorld.w;
        float fogNow = CQ_FogAmountFrom(fogWorld.xyz, u_CameraPos), fogPrev = CQ_FogAmountFrom(fogWorld.xyz, u_PrevCameraPos);
        CQ_BRANCH if (fogPrev < 0.98)
            historyLin = max(CQ_Frame.FogColor.rgb + (historyLin - CQ_Frame.FogColor.rgb) * ((1.0 - fogNow) / (1.0 - fogPrev)), vec3(0.0));
    }
    const vec3 historyBeforeLight = historyLin;   // the history before the light scaling (written as it is to a frozen pixel)
    // A lighting change, only in frames in which the engine reports one (FollowLight)
    bool lightChanged = false;
    // Spark / smoke samples do not enter the light ratio: the particle's brightness inflated the ratio, the history was scaled
    // wrongly, and round trails stayed where the sparks passed
    int particleSamples = 0;   // one bit per 3x3 sample
    CQ_BRANCH if (u_HasReactive == 1 && u_LightingChanged == 1)
        CQ_LOOP for (int i = 0; i < 9 * cqLoopOne; ++i)
            particleSamples |= texture(u_Reactive, v_UV + vec2(i % 3 - 1, i / 3 - 1) * u_Texel).r > 0.003 ? 1 << i : 0;
    CQ_BRANCH if (u_LightingChanged == 1 && closestDepth < 1.0)
        lightChanged = FollowLight(historyLin, hn, histSize, curLinSum, particleSamples);
    vec3 history = RGBToYCoCg(Compress(historyLin));
    CQ_BRANCH if (u_CameraStill == 0 && closestDepth < 1.0 && farDepth > closestDepth && !hasObjectVelocity && !offsetBand && !movingNow && !freezeHistory)
    {
        float renew = 0.0;
        vec3 shifted = history + BackgroundShift(prevUV, closestW, farDepth, history, renew);
        history = clamp(shifted, min(history, nmin), max(history, nmax));
        CQ_BRANCH if (renew > 0.0)
            history = mix(history, RGBToYCoCg(WideColour()), renew);
    }

    // Variance clipping (intersected with min / max). On static pixels the box widens: subpixel-thin lines (the gaps
    // between cubes, stair steps) are not drawn at all in some jitter frames; a narrow box clips the history in those
    // frames and the line blinks (Unreal TAA also trusts the history more on static pixels). On a moving object (a
    // firing weapon, a falling cube, an animated character) and where it left, tight clipping: no trail.
    float speed = length(velocity / u_Texel);
    float stillness = 1.0 - clamp(speed / 0.75, 0.0, 1.0);
    // The surface's look is changing: when the camera turns around an object its faces turn, one becomes visible while its
    // neighbour disappears. The paths without clipping / with wide clipping (static, trusted, calm, flicker hold) kept the light
    // colour of the disappearing face on the face next to it: whiteness on the sides of the blue cubes while rotating in the
    // Viewport, gone when stopping (not when turning in place). A pixel whose view direction turns more than ~0.2° per frame
    // does not take these paths; while walking the rotation is 0.1-0.3° on cubes at 10-14 m
    float turnTrust = 1.0 - smoothstep(0.003, 0.006, viewTurn);
    stillness *= turnTrust;
    // A moving object's shadow: if the pixel's world point is in the shadow volume of a moving object (its place this or the
    // previous frame) and was in shadow this or the previous frame, it is clipped tightly like a moving object; if its
    // brightness changed (a shadow came / went) the history weight drops with the difference. The shadow moves to its new
    // place without delay, and no trail stays at the old place. Static shadows outside these volumes and thin details (stairs,
    // the gaps between cubes) keep trusting the history.
    vec4 stateBefore = texelFetch(u_State, hn, 0);
    float ageBefore = floor(max(stateBefore.y, 0.0) * 0.5 + 1e-3);
    float shadowBefore = stateBefore.y - 2.0 * ageBefore;
    // 386: the carried history was sampled at the old resolution (soft when magnified): its age is lowered to 2, in the following
    // frames new samples accumulate with 1 / (age + 1) weight (like the warm-up cycle), and the settled history's 98.5 % weight
    // does not keep the soft image long
    CQ_BRANCH if (u_HistoryCarry == 1)
        ageBefore = min(ageBefore, 2.0);
    // Fade at the shadow distance: as the sun shadow approaches the boundary of the last cascade it opens up along a band by the
    // view depth (Lighting.glsl CQ_SunShadow). While the camera moves away the band advances along the ground toward the camera,
    // and the shadow of the same point opens up frame by frame; the trusted surface and the flicker hold kept the old dark
    // shadow: while moving away with the wheel in the viewport the fading shadow left a faint trail and dark dots behind it,
    // which softened when stopping. The change of the fade for this point from the previous frame to this frame is computed from
    // two depths with the same formula: no guessing, it never kicks in at a shadow edge / when firing / while walking (the depth
    // outside the fade band)
    bool shadowShift = false;
    CQ_BRANCH if (u_HasShadowMask == 1 && u_ShadowFade.y > 0.0 && centerDepth < 1.0 && (shadowNow < 0.99 || shadowBefore < 0.99))
    {
        vec4 fw = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        float wPrev = (u_PrevViewProj * (fw / fw.w)).w;
        float fadeStart = u_ShadowFade.x - u_ShadowFade.y;
        float fadeNow = clamp((ViewW(centerDepth) - fadeStart) / u_ShadowFade.y, 0.0, 1.0);
        float fadePrev = clamp((wPrev - fadeStart) / u_ShadowFade.y, 0.0, 1.0);
        shadowShift = abs(fadeNow - fadePrev) > 0.01;
    }
    // State w: the local mean brightness (0..1) + 2 x the magnification blur counter (0..8)
    float blurBefore = floor(stateBefore.w * 0.5 + 1e-3);
    float meanBefore = stateBefore.w - 2.0 * blurBefore;
    // On a light change the local mean counts in the new light too (the history was scaled): a settled / calm pixel
    // stays settled
    CQ_BRANCH if (lightChanged)
        meanBefore = boxMean.x;
    // Magnification / minification (zooming in the viewport, fast back and forth): the history is resampled with scaling every
    // frame and blurs. When the camera stopped this blurry history was averaged with a high weight, and the cubes stayed
    // blurry / ghosted for 1-2 seconds and then sharpened. The growth from the motion difference of neighbouring pixels (pixel
    // / pixel); while scaling and for the next 8 frames the history weight is low: the blurry history is replaced by new sharp
    // frames in a few frames. While walking the growth is very small
    // The growth ratio: how much the surface point's distance to the camera changed this frame (the previous / current view
    // distance). When the camera gets closer the image grows by this ratio; when rotating the distance barely changes (the
    // velocity difference of neighbouring pixels also grew toward the screen edge when rotating, turned off the gap protection
    // while rotating and made it blink)
    float zoomRate = 0.0;
    float magnify = 0.0;   // closing in: the image's growth ratio this frame (0 when moving away)
    int gapSeen = 0;
    float gapSlide = 0.0;
    CQ_BRANCH if (u_CameraStill == 0 && closestDepth < 1.0 && !hasObjectVelocity && prevClip.w > 0.0)
    {
        // A field of view change (right-click aim, a scope) also magnifies the image by the focal length ratio, the distance does
        // not change. Only the distance used to be checked: while aiming the image counted as still, the history magnified every
        // frame was kept at 98 % weight, the pyramid's edges were blurry / jagged, and the gaps between the cubes stayed thick and
        // white
        float distRatio = prevClip.w / max(ViewW(closestDepth), 1e-4) * u_ProjScale;
        zoomRate = abs(distRatio - 1.0);
        magnify = max(distRatio - 1.0, 0.0);
        gapSlide = GapSlide(prevClip);
    }
    bool zoomNow = zoomRate > 0.05;   // zooming with the wheel: the image grows by more than 5 % in a frame (2-3 % while walking near a wall)
    bool dynamicShadow = false;
    CQ_BRANCH if (nearMovingShadow)
    {
        // 379: only if the shadow really changed (the 3x3 mean by more than one ninth): a thin shadow line blinking with the jitter keeps the
        // history
        dynamicShadow = nearMovingShadow && (shadowNow < 0.9 || shadowBefore < 0.9) && abs(shadowNow - shadowBefore) > (shadowCarried ? 0.5 : 0.12);
    }
    float shadowReset = dynamicShadow ? smoothstep(0.2, 0.5, abs(shadowNow - shadowBefore)) : 0.0;
    bool shadowChanged = dynamicShadow;
    // Liste 4 item 4: the ambient occlusion a moving object casts on the surface under / beside it moves with the object (a cube pushed over the
    // cube under it): the history kept the old occlusion, and a light band stayed in front of the cube while it was pushed (SSAA shows none). Within
    // the occlusion's reach of a moving object, a change of the blurred occlusion between the drawing the history comes from and this one drops the
    // history like a moving shadow does; elsewhere, and where the occlusion did not change, nothing is different
    CQ_BRANCH if (u_HasAOChange == 1 && u_ShadowBoxCount > 0 && centerDepth < 1.0 && !shadowChanged)
    {
        vec4 aw = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        CQ_BRANCH if (NearMovingBox(aw.xyz / aw.w, u_AOReach))
        {
            // The occlusion is already blurred (SSAOBlur): one bilinear sample of each (a 3x3 mean here cost the TAA pass 15 % on the RX 580 even
            // where it never ran, the register pressure of the unrolled loop)
            float aoDelta = abs(texture(u_AONow, v_UV).r - texture(u_AOPrev, prevUV).r);
            // 0.03: since the SSAO blur is the wide one around moving objects (SSAOBlur.cqsh) the occlusion there is clean enough for a
            // lower threshold; with 0.06 a row whose occlusion changed by less kept its old history and showed as a light line along the pushed
            // cube's edge (the user's photo of 22 December; light pixels in the contact region 272 -> 221 in that frame)
            CQ_BRANCH if (aoDelta > 0.03)
            {
                shadowChanged = true;
                shadowReset = max(shadowReset, smoothstep(0.03, 0.25, aoDelta));
            }
        }
    }
    // If the pixel itself is on a solid object with an exact motion vector (and the nearest depth has the same motion) the
    // history comes from the right place: it is not clipped tightly like a moving object (a camera-attached weapon does
    // not flicker, wobble while jumping / turning). Edge pixels (the centre in the background) and where the object left
    // keep being clipped tightly
    bool centerExact = false;
    bool centerOnExactObject = false;   // 397: the pixel's own sample is on that object (not an edge pixel whose centre is in the background)
    CQ_BRANCH if (hasObjectVelocity && objectVelocity.z > 0.75)
    {
        vec4 cv = texelFetch(u_Velocity, clamp(ivec2(v_UV * vec2(textureSize(u_Velocity, 0))), ivec2(0), textureSize(u_Velocity, 0) - 1), 0);
        centerExact = cv.x < 5000.0 && cv.z > 0.75 && length((cv.xy - objectVelocity.xy) / u_Texel) < 0.5;
        centerOnExactObject = centerExact;
        // OWN-3: an object with an exact vector that moves less than a quarter pixel a frame (the arms' idle animation, now with exact
        // skinned vectors): its silhouette's history comes from the right place too, the sub-pixel move uncovers nothing; strict clamping
        // there let each frame's jittered edge through and the hands' outline flickered
        centerExact = centerExact || length(objectVelocity.xy / u_Texel) < 0.25;
    }
    // A slowly sliding trusted surface (the far wall top / ground lines while walking, the damping right before stopping): the
    // history comes from the right place (the same distance, not a moving object / shadow). Motion clipping clipped thin edges
    // differently every other frame with the jitter cycle and made the sky's lower edge and the gaps between the cubes
    // flicker: below 3 pixels of velocity the clipping is as wide as when static, and the history weight high. In fast motion
    // (jumping, turning) the old behaviour (the last pass FXAA included)
    float trust = 0.0;
    float clipTrust = 0.0;   // 367: the clip box's width on a static surface whose history agrees with this frame (below)
    // OWN-3: a pixel next to a slowly moving object's silhouette (the pistol and arms in their idle sway) that has no sample of it this frame
    // but had one in the previous frame (the history's motion flag) and moved less than half a pixel then (the state's motion share is 0):
    // like the slow exact silhouette above, the sub-pixel move uncovers nothing. Clamped tightly, the edge came and went with the jitter
    // (the viewmodel's pixels changing by more than 16 levels between frames: native TAA 1247 over 60 frames, SSAA 8)
    // (the motion share without the +2 flag of a young / rejected history: a tightly clamped edge pixel stayed young every frame)
    float motionShareBefore = stateBefore.x >= 2.0 ? stateBefore.x - 2.0 : max(stateBefore.x, 0.0);
    bool slowEdgeBefore = !movingNow && movedBefore && VelocityInFrame() && motionShareBefore < 0.001;
    CQ_BRANCH if (((movingNow || movedBefore) && !centerExact && !slowEdgeBefore) || shadowChanged)
    {
        stillness = 0.0;
        sameSurface = false;
    }
    // 397: inside an object moving with an exact motion vector (the pistol returning from a shot's kickback) the moving-shadow volume does
    // not block the trusted path: the object lies in its own volume, and its surface's history comes from the right place (a shadow that
    // really changes still counts above). The pistol's dark lines and edges lost their contrast to the tight clipping for the ~25 frames of
    // the kickback's return (their darkness 0.67-0.70 of SSAA's, SSAA 0.92-0.99)
    else CQ_BRANCH if (closestDepth < 1.0 && (!nearMovingShadow || centerOnExactObject) && !shadowShift)
    {
        float tol = 0.03 * prevClip.w + 0.02;
        float depthMatch = 1.0 - smoothstep(tol, 2.0 * tol, abs(storedW - prevClip.w));
        trust = depthMatch * (1.0 - smoothstep(1.5, 3.0, speed)) * turnTrust;
        // 367: flying fast back and forth along a wall top in the Viewport, the tile lines of its top surface faded while moving and came back
        // when stopping (the user's images 38-40; the gain of SSAA's line pattern in the moving frames: 0.940 of SSAA's, the worst frames 0.88; 0.968 / 0.903 now).
        // The lines are thinner than a pixel at that angle: in many frames no sample of the 3x3 lies on them, and the history (which has them)
        // was clipped to this frame's range every frame. The trusted path's wide box was off: the view direction to a near point turns while
        // moving (turnTrust, which keeps view-dependent shading from lagging while orbiting) and the image slides more than 3 pixels a frame.
        // A static surface whose history comes from the same depth is clipped widely when the history's low frequencies (its 2x2 bilinear
        // mean around its place) agree with this frame's 3x3 mean: the shading did not change, only the sub-pixel detail differs (a changing
        // highlight or shadow moves the mean and keeps the tight clip, like Unreal TSR's shading rejection). Only the clip box widens; the
        // history weight is unchanged
        // (Without a turn in the view direction the trust is full whatever they say: their four reads only where they count)
        float agree = 0.0;
        CQ_BRANCH if (turnTrust < 1.0 && depthMatch > 0.0)
        {
            vec2 ht = u_Texel * 0.75;
            vec3 histLow = 0.25 * (texture(u_History, prevUV + vec2(-ht.x, -ht.y)).rgb + texture(u_History, prevUV + vec2(ht.x, -ht.y)).rgb
                                 + texture(u_History, prevUV + vec2(-ht.x, ht.y)).rgb + texture(u_History, prevUV + vec2(ht.x, ht.y)).rgb);
            float lowY = RGBToYCoCg(Compress(max(histLow, vec3(0.0)))).x;
            agree = 1.0 - smoothstep(0.35, 0.8, abs(lowY - boxMean.x) / (boxSigma.x + 0.01));
        }
        clipTrust = depthMatch * max(turnTrust, agree);
    }
    float wide = max(stillness, clipTrust);
    vec3 mean = boxMean;
    vec3 sigma = boxSigma;
    float gamma = mix(1.25, mix(2.5, 4.0, clipTrust), wide);
    // The two surfaces of an edge pixel sliding relative to each other (parallax, pixels a frame; also the flicker hold's limit below)
    float parallaxPx = 0.0;
    CQ_BRANCH if (closestDepth < 1.0 && farDepth > closestDepth && !hasObjectVelocity && u_CameraStill == 0)
    {
        vec4 qa = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
        vec4 qb = u_InvViewProj * vec4(farUV * 2.0 - 1.0, farDepth * 2.0 - 1.0, 1.0);
        vec4 pa = u_PrevViewProj * (qa / qa.w);
        vec4 pb = u_PrevViewProj * (qb / qb.w);
        parallaxPx = length(((closestUV - (pa.xy / pa.w * 0.5 + 0.5)) - (farUV - (pb.xy / pb.w * 0.5 + 0.5))) / u_Texel);
    }
    // A thin gap (between the cubes): both sides of the gap are surrounded by the nearest surface (front faces at the same
    // distance). The gap slides with the front faces and does not count as edge parallax even if its inside looks deep (in the
    // gaps on the right the depth of what is behind showed, the gap was not held, and it blinked while walking sideways)
    CQ_BRANCH if (parallaxPx >= 0.06 || (u_CameraStill == 0 && closestDepth < 1.0 && GapW(farDepth) > GapLimit(GapW(closestDepth))))
    {
        float cw = GapW(closestDepth);
        // One bit per axis sample that lies on the nearest surface (bits, not an array a loop indexes: see LanczosWeights)
        int near = 0;
        CQ_LOOP for (int k = 0; k < 8 * cqLoopOne; ++k)
        {
            float ad = AxisDepth(k);
            near |= ad < 1.0 && GapSame(GapW(ad), cw) ? 1 << k : 0;
        }
        // Bits: 0 left1, 1 right1, 2 up1, 3 down1, 4 right2, 5 left2, 6 down2, 7 up2. Both sides of an axis
        bool enclosed = ((near & 33) != 0 && (near & 18) != 0) || ((near & 132) != 0 && (near & 72) != 0);
        // (what is seen through it is resolved apart from the surface in front: ResolveGap)
        CQ_BRANCH if (enclosed)
        {
            parallaxPx = 0.0;
            gapSeen = GapBetween(near, GapSame(GapW(centerDepth), cw), GapW(farDepth) > GapLimit(cw));
        }
    }
    // Liste 6 items 3 and 6: the history of an edge pixel comes along with its nearer surface, and its background share comes from where that
    // surface was before: running up the ramp the sides of the target's post carried the sky down over the wall behind it, and the corner of a
    // pyramid cube carried the sky over the wall's top while strafing. The wide box did not clip it: with a dark post and a grey wall in the
    // 3x3 the mean + 4 sigma reaches far above both (the post's sides at 104-142 levels ten rows deep, SSAA 78-83). Where the two
    // surfaces slide relative to each other the box stays within this frame's samples
    float slide = smoothstep(0.06, 0.25, parallaxPx);
    vec3 lo = mix(max(mean - sigma * gamma, nmin), mean - sigma * gamma, wide);
    vec3 hi = mix(min(mean + sigma * gamma, nmax), mean + sigma * gamma, wide);
    lo = mix(lo, max(lo, nmin), slide);
    hi = mix(hi, min(hi, nmax), slide);
    vec3 center = 0.5 * (hi + lo);
    vec3 extent = max(0.5 * (hi - lo), vec3(1e-5));
    vec3 rawHistory = history;
    vec3 offset = history - center;
    vec3 unit = abs(offset / extent);
    float maxUnit = max(unit.x, max(unit.y, unit.z));
    // Every channel is limited to its own range (the brightness and the hue separately). Pulling the history toward the
    // box centre with a single ratio, in a neighbourhood with almost the same hue like a grey wall and the sky (hue width
    // ~0), also pulled the brightness to the dark centre of the box at the smallest hue deviation: while walking, when the
    // camera tilted, single-frame dark breaks appeared in the sky row right above the wall top and the lower part of the
    // sky flickered
    CQ_BRANCH if (maxUnit > 1.0)
    {
        history = clamp(history, center - extent, center + extent);
        // When per-channel clipping falls into a corner of the box a negative channel may come out in RGB (zeroed, the pixel
        // darkens: black squares on the stairs). Then the history is pulled toward this frame's filtered colour up to where
        // it enters the box (a mix of two real colours, no negative channel)
        CQ_BRANCH if (any(lessThan(YCoCgToRGB(history), vec3(-1e-4))))
        {
            vec3 cur = RGBToYCoCg(WideColour());
            vec3 clo = center - extent, chi = center + extent, d = cur - rawHistory;
            float t = 0.0;
            CQ_LOOP for (int c = 0; c < 3 * cqLoopOne; ++c)
            {
                CQ_BRANCH if (rawHistory[c] < clo[c]) t = max(t, (clo[c] - rawHistory[c]) / max(d[c], 1e-6));
                else CQ_BRANCH if (rawHistory[c] > chi[c]) t = max(t, (chi[c] - rawHistory[c]) / min(d[c], -1e-6));
            }
            history = rawHistory + clamp(t, 0.0, 1.0) * d;
        }
    }
    // A still camera + the same surface: the history may go slightly outside the box (subpixel lines are not drawn
    // at all in some frames, and the box does not contain them in that frame). A wide margin toward the dark side
    // (thin dark gaps), a narrow one toward the bright side (a glow / muzzle flash light leaves no trail)
    CQ_BRANCH if (sameSurface)
    {
        // The margins only while the image barely shifts (< 0.1 px / frame): so a dark history leaves no trail behind a
        // slowly sliding edge (the top of a jump)
        float stillHold = nearMovingShadow ? 0.0 : stillness * (1.0 - clamp(speed / 0.1, 0.0, 1.0));
        // The margin is in brightness (a thin dark gap): narrow in hue (when firing while standing, the purple wings of the
        // muzzle flash stayed as a thin line on the cube for a few frames with the hue margin)
        vec3 below = vec3(0.2, 0.015, 0.015) * stillHold;
        vec3 above = vec3(0.04, 0.015, 0.015) * stillHold;
        history = clamp(rawHistory, history - below, history + above);
    }

    // Less trust in the history in fast motion and with a large difference; more while static
    float feedback = clamp(u_Feedback - clamp(speed * 0.01, 0.0, 0.2), 0.5, 0.97);
    feedback = mix(feedback, max(feedback, 0.96), trust);
    // Stillness age: for how many frames the pixel has not moved. When the camera stops, a cumulative mean in the first
    // frames (1/2, 1/3, 1/4 ...): the history clipped tightly during motion settles in a few frames (the jitter cycle).
    // With a fixed 0.95 feedback the settling took 1-2 seconds, during which the thin gap between the cubes blinked
    // The state z package: the stillness age (0..31) + 32 x (2 x the flicker score (0..16) + the history was outside the
    // box last frame)
    float zHi = floor(max(stateBefore.z, 0.0) / 32.0 + 1e-3);
    float stillBefore = max(stateBefore.z, 0.0) - 32.0 * zHi;
    CQ_BRANCH if (u_HistoryCarry == 1)
        stillBefore = min(stillBefore, 1.0);
    float flickerBefore = floor(zHi * 0.5 + 1e-3);
    bool outsideBefore = zHi - 2.0 * flickerBefore > 0.5;
    // 327 / 328: when only the field of view widens (releasing the aim) the history is resampled at a smaller scale and stays sharp: the
    // stillness age is kept instead of restarting the cumulative mean (1/2, 1/3 ...) after the zoom, which made the gaps between the cubes
    // blink for ~0.3 s. While it lasts the pixel is not "settled" (below): it is clipped as a moving pixel. Not on a moving object
    // (the camera-attached pistol and arms are drawn with their own field of view and move back from the aim pose): keeping their age
    // left dark spots of the pistol's previous pose on it for ~10 frames (ads_fire_trail_ssaa 0.1 -> 2.2 pixels off per frame)
    bool centerOnMover = u_HasVelocity == 1 && texelFetch(u_Velocity, clamp(ivec2(v_UV * vec2(textureSize(u_Velocity, 0))), ivec2(0), textureSize(u_Velocity, 0) - 1), 0).x < 5000.0;
    // 397: a pixel inside an object moving slowly (under half a pixel a frame) with an exact motion vector counts its still age too: its
    // history comes from the right place, and after a fast move (a shot's kickback) the re-accumulation below (the equal-weight mean of the new
    // frames) starts while it slows down instead of after it stops. The pistol's lines stayed soft for ~25 frames of the kickback's sub-pixel
    // return. It does not settle while it moves (settled needs real stillness)
    bool slowExactInside = centerOnExactObject && speed < 0.5;
    float stillAge = (stillness > 0.99 || slowExactInside) ? min(stillBefore + 1.0, 31.0) : ((u_MinifyHold == 1 && !centerOnMover) ? stillBefore : 0.0);
    // The narrow filter only when the camera has been still for a few frames, gradually: when the filter changed on every
    // still frame, while rotating with the mouse (single still frames in between) the image was sharp one frame and soft the
    // next and blinked
    current = narrowSum / max(narrowWeight, 1e-4);
    vec3 currentAtPixel = current;
    CQ_BRANCH if (offsetBand)
        current = currentAtOffset;
    // Re-accumulation when stopping after motion (like Unreal's camera cut): during motion or zooming the history is
    // resampled every frame and blurs. When stopping this blurry history stayed in the accumulation for 1-2 seconds (after
    // moving away and closer the cubes were blurry / ghosted, then sharpened). In the first 16 still frames after motion
    // (the jitter cycle) the history is only the equal-weight mean of the new frames taken from this camera: sharp in 16
    // frames
    // A real stop: the camera did not move for at least 3 consecutive frames (single still frames in between while
    // rotating with the mouse do not count; restarting the accumulation in them showed the raw frame and flickered)
    float blurAge = ((speed > 1.0 && u_MinifyHold == 0) || zoomNow) ? 8.0 : (stillAge >= 18.0 ? 0.0 : blurBefore);
    bool restart = stillAge >= 3.0 && blurAge > 0.0;
    // A settled static pixel: the camera and the scene have not moved for a few frames, the local brightness (the 3x3
    // mean, smoothed over time) did not change. Subpixel-thin gaps (between the cubes) and edges against the sky are
    // drawn only in some frames of the jitter; neighbourhood clipping clipped the history in those frames and made them
    // blink. In a settled pixel there is no clipping and the accumulation lasts longer (at most 0.985): the history
    // settles to the mean of the jitter cycle. When the light changes (a muzzle flash) the local mean jumps and the pixel
    // is clipped again (no trail)
    float meanY = boxMean.x;
    // Pixels in (and around) a moving object's shadow volume do not settle: so the old state leaves no trail when the shadow
    // comes and goes
    bool strongNow = ((movingNow || movedBefore) && !centerExact) || shadowChanged;
    bool settled = stillAge >= 8.0 && stillness > 0.99 && !nearMovingShadow && abs(meanY - meanBefore) < 0.12;
    // While slowing down (when stopping suddenly while walking the camera settles in half a second): no clipping on a trusted pixel sliding slower than
    // 1 pixel whose local brightness does not change either; the gaps between the cubes blinked throughout the settling
    // While closing in / moving away (the image scales by more than 0.8 % per frame; below 0.5 % when rotating) the calm path is not used: in the middle
    // of the screen the velocity stayed below 1 pixel, and the history resampled every frame with 0.98 weight blurred (blurry for 1-2 seconds when
    // stopping)
    bool calm = trust > 0.9 && speed < 1.0 && zoomRate < 0.008 && !nearMovingShadow && abs(meanY - meanBefore) < 0.08;
    // A settled / calm pixel (the camera is still or very slow): the box widens by a small margin. Small deviations the
    // jitter leaves are kept (while rotating with the mouse the image was pulled to a single jittered frame in the still
    // frames in between and flickered); a large change (the muzzle flash light, the blurry history of zooming) is still
    // clipped, no trail or broken patch stays
    CQ_BRANCH if ((settled || calm) && !strongNow)
    {
        vec3 margin = vec3(0.04, 0.02, 0.02) * (1.0 - slide);
        history = clamp(rawHistory, center - extent - margin, center + extent + margin);
    }
    // A settled / calm pixel is now clipped (its long accumulation goes on): when the camera stopped the history was kept at
    // 98.5 % without clipping, after zooming in the viewport and stopping the old image stayed as a faint copy for 1-2 seconds,
    // and when firing while standing the muzzle flash light faded differently pixel by pixel and looked broken frame by frame.
    // The flicker hold (like Unreal TSR's flicker detection): subpixel detail (the gaps between cubes, a step edge) is drawn
    // only in some frames of the jitter, and the history stays inside the box one frame and outside the next; such an
    // intermittently deviating pixel is not clipped. A history that changed once (the flash light, a passing object, zooming) or
    // stays outside in the same direction all the time is clipped. A pixel with two surfaces sliding relative to each other at
    // its edge (the ground / wall behind the cube) or with the sky is not held (a trail would stay)
    // The flicker test counts a history outside the box by more than 0.01 (as TAAU does): a smooth glossy surface whose view-dependent shading
    // changes while walking (the ArchViz TV screen, Liste 3 items 9 / 11) has a tiny box, and its history sat right at the box's edge: pixels
    // went in and out by fractions of a level, the counter rose in random pixels, those were held unclipped next to clipped neighbours and
    // the screen looked grainy while walking (clean when still, clean with SSAA / without AA). A thin line missing from a jittered frame lies
    // far outside the box and still counts
    bool outsideNow = any(greaterThan(abs(offset) - extent, vec3(0.01)));
    bool historyValid = closestDepth < 1.0 && farDepth < 1.0 && abs(storedW - prevClip.w) < 0.03 * prevClip.w + 0.02
                        && !((movingNow || movedBefore) && !centerExact) && !nearMovingShadow && !shadowChanged && parallaxPx < 0.06;
    // In a pixel where the light changes (the muzzle flash flickers) a change between inside / outside the box does not count
    // as a flicker, but the counter is not reset either: holding is safe since the history is scaled to the new light. The
    // flash frame used to reset the counter, the hold of thin lines went away, and the recoil motion right after clipped and
    // erased the lines on the cube (whitening). Limiting the hold by geometry also left out the distant cube gaps (a small
    // depth difference) and made them blink
    // The inside / outside change of a pixel whose shadow fades does not count as a flicker either (a light change, not a thin
    // line) and is not held
    float flicker = historyValid ? clamp(flickerBefore - 1.0 + ((outsideNow != outsideBefore && !lightChanged && !shadowShift) ? 6.0 : 0.0), 0.0, 16.0) : 0.0;
    // The flicker counter of a pixel an object left restarts too (the old counter was for the object's edge; the hold would keep the
    // history without clipping)
    CQ_BRANCH if (vacated)
        flicker = 0.0;
    // The hold is off in an orbit too (the view direction turns more than 0.46° per frame); while walking sideways the rotation is
    // 0.31° on cubes at 14 m, the hold stays
    // 382 / 383: a thin bright line (the neon edge strip of a far platform in the Parkour menu, thinner than a pixel) is drawn only in
    // some frames of the jitter; with the menu camera's slow orbit the 3x3 box clipped it in every frame without it, the history
    // stayed inside the dimmed box, and the counter rose only to 2-5: the strip looked dashed (and a fifth dimmer than SSAA). A history
    // above the box (brighter) is held from half the count: a single change of a static pixel gets one or two held frames at most, and
    // a dark history (the gaps between cubes) keeps the full count. Not for 30 frames after a light change: the ceiling lit by a muzzle
    // flash kept its brightness for a few frames after the flash (taau_fire_recoil_whitening's SSAA reference, which runs through this
    // resolve with Temporal Stability)
    bool brightHold = flicker >= 4.0 && rawHistory.x > center.x + extent.x && u_LightingSince > 30;
    bool hold = historyValid && (flicker >= 8.0 || brightHold) && !restart && viewTurn < 0.008 && !shadowShift;
    // In a frame where the light changes, the rescaled history is the best estimate: it is not clipped and its weight stays high. If the
    // jittered sample of these frames had no thin line, the line faded (27 % over three flash frames) and stayed broken on the ground
    // On a silhouette (two surfaces in the 3x3) the newly scaled history is not trusted: in the flash frames the edge's previous place
    // showed as a thin line
    bool relit = historyValid && lightChanged && !restart && ViewW(farDepth) < closestW * 1.02 + 0.02;
    CQ_BRANCH if (hold || relit || offsetMissed)
        history = rawHistory;
    // A slowly sliding sky edge (while walking, when the camera tilts the wall top / sky edge slides perpendicular by less than
    // 1 pixel per frame): with the jitter an edge pixel samples the sky one frame and the wall the next, and a narrow box
    // clipped the edge's in-between tone every other frame and made single-frame dark breaks in the sky's lower row. The box is
    // the min / max of the ±2-pixel footprint (both faces inside, an old colour outside is still clipped), the weight high.
    // Sliding along the edge does not change the look: only the perpendicular velocity
    vec2 velPx = velocity / u_Texel;
    float perpSpeed = dot(skyDir, skyDir) > 0.01 ? abs(dot(velPx, normalize(skyDir))) : speed;
    bool silhouetteSlow = skyNear && closestDepth < 1.0 && perpSpeed < 1.0 && speed < 4.0 && !settled
                          && !((movingNow || movedBefore) && !centerExact) && !nearMovingShadow && !shadowChanged;
    // Liste 6 item 3: only this frame's 3x3 where the two surfaces slide (the post's sides kept the sky two rows down over the wall)
    // Read here and not at the start: six values less to carry through the whole program, four reads less in every other pixel
    vec3 emin = nmin, emax = nmax;
    CQ_BRANCH if (silhouetteSlow || (shadowCarried && !offsetMissed))
        WidenBox(emin, emax);
    CQ_BRANCH if (silhouetteSlow)
        history = clamp(rawHistory, mix(emin, nmin, slide), mix(emax, nmax, slide));
    // The edge of a carried shadow: the +-2 pixel range as well. A frame whose samples all missed the shadow does not clip it away (while
    // walking too, where the pixel is not in the sub-pixel band); shadowBefore is a running mean here, so this ends after a few frames
    CQ_BRANCH if (shadowCarried && !offsetMissed)
        history = shadowNow >= 0.98 ? rawHistory : clamp(rawHistory, emin, emax);
    // The thin shadow of a standing object on a standing surface (the target posts' and boards' shadows on the floor under the bridge, 0.7 pixels tall)
    // while the camera moves: in the frames whose samples all missed it the box holds only the lit floor, the shadow was clipped away and
    // came back slowly; walking, only a third of its contrast was left. It sticks to the surface, so the history from the same surface is
    // right: such a frame does not lighten it. The kept shadow value is a running mean, so a shadow that really left ends this in a few frames
    bool shadowStanding = u_HasShadowMask == 1 && !nearMovingShadow && !shadowShift && centerDepth < 1.0 && !hasObjectVelocity && !movingNow && !movedBefore
                          && abs(storedW - prevClip.w) < 0.03 * prevClip.w + 0.02 && ViewW(farDepth) < closestW * 1.2 + 0.05;
    CQ_BRANCH if (shadowStanding && !lightChanged && shadowBefore < 0.95 && shadowNow > shadowBefore + 0.06 && rawHistory.x < history.x)
        history = rawHistory;
    float meanOut = (stillAge > 0.0 || trust > 0.5) ? mix(meanBefore, meanY, 0.25) : meanY;
    float accumulate = stillAge >= 31.0 ? (settled ? 0.985 : 0.96) : min(1.0 - 1.0 / (stillAge + 2.0), settled ? 0.985 : 0.96);   // 0.67, 0.75, 0.8 ...
    feedback = mix(feedback, stillAge > 0.0 ? accumulate : max(feedback, 0.95), stillness);
    // A surface whose lighting changes (a shadow came / went): the old colour is now wrong, the history weight drops with the
    // change
    // A slowing calm pixel: a long accumulation as when static (at 0.96 the 8 jitter positions wobbled by ~2 % every frame in a
    // thin gap)
    CQ_BRANCH if (calm)
        feedback = max(feedback, 0.98);
    CQ_BRANCH if (hold)
        feedback = max(feedback, 0.96);
    CQ_BRANCH if (relit)
        feedback = max(feedback, 0.98);
    // Liste 6 item 6: 0.98 while the edge slides slowly; from 2 pixels a frame 0.94. Every frame samples the history anew and softens it a little; with
    // the weight of 50 frames the top edge of the pyramid's cubes was spread over two rows, with a light notch where the edge steps to the next row
    CQ_BRANCH if (silhouetteSlow)
        feedback = mix(0.98, 0.94, clamp((speed - 0.5) / 1.5, 0.0, 1.0));
    // The weight is not changed while closing in / moving away (when lowered, thin detail like the gaps between cubes
    // blinked while closing in and when stopping); the history blurred by magnification is dropped by the re-accumulation
    // (below) when the camera stops
    CQ_BRANCH if (restart)
    {
        // The mean of the new frames taken from this camera: not clipped (from the same place, it cannot be a trail),
        // only this frame on the first frame
        // On the first frame of the stop the share of the old (blurry) history is half, then it decreases with 1 / (n +
        // 1): 6 % in 16 frames
        history = rawHistory;
        // The old history's share is at least 0.85 (0.95 in a gap thinner than a pixel, below): while the single jittered frame's share was large, thin detail (the
        // gaps between cubes) blinked for a moment when stopping
        float n = stillAge - 2.0;
        feedback = max(n / (n + 1.0), 0.85);
    }
    // An opened area (the history from another surface: the newly visible part of a wall when coming out from behind a
    // cube): the old colour is wrong, and the dragged lines and the single frame's noise looked wavy. The history is trusted
    // little, it settles to this surface's colour in a few frames
    CQ_BRANCH if (disoccluded)
        feedback = min(feedback, 0.6);
    CQ_BRANCH if (skyRevealed)
        feedback = 0.0;
    // An area opened at an edge: while the camera moves there was a clearly NEARER surface (an occluder) at this point in the
    // history. When coming out from behind a wall / cube, the top and bottom edges of the far wall in front (which did not enter
    // the inner pixel test above since there is sky or a second surface in the 3x3) carried the occluder's light colour and
    // looked short-scratched / wavy. While still (even if the nearest depth of an edge pixel changes every other frame with the
    // jitter) it does not trigger
    // ALL 4 resampled pixels of the history belong to a clearly nearer surface (the sky pixels 2+ pixels above the edge included:
    // the stored distance of the sky is the far plane). The edge shifting every other frame with the jitter changes only part of
    // the footprint and does not trigger it
    // In a sky pixel the surface in the history must be clearly nearer than EVERY surface within ±2 pixels. The history's alpha
    // is the 3x3's nearest distance: the sky pixel 1 pixel above the wall top stores the wall's distance too. While walking, when
    // head bob shifted the edge by 1 pixel, the sky pixel 2 pixels above the edge (its 3x3 fully sky, the compared distance the
    // far plane) counted as a disocclusion, its history was dropped and a single jittered frame was shown: a single-frame dark /
    // light flicker on the line where the sky meets the wall (most while walking sideways)
    float nearW = closestDepth < 1.0 ? ViewW(closestDepth) : 1e9;
    CQ_BRANCH if (plusDepth < 1.0)
        nearW = min(nearW, ViewW(plusDepth));   // (the view distance grows with the depth: the nearest sample's)
    bool edgeDisoccluded = !disoccluded && u_CameraStill == 0 && !hasObjectVelocity && prevClip.w > 0.0
                           && fpMaxW < prevClip.w * 0.85 - 0.05 && !((movingNow || movedBefore) && !centerExact)
                           && (centerDepth < 1.0 || fpMaxW < nearW * 0.85 - 0.05);
    CQ_BRANCH if (edgeDisoccluded)
    {
        history = clamp(rawHistory, nmin, nmax);
        feedback = min(feedback, 0.25);
    }
    // A disocclusion (from the previous frame's depth, with the pixel's own point): the history is clipped only to the range of the
    // samples belonging to this point's surface (the occluder colours in the 3x3 do not enter the range), its weight low
    bool revealedPD = false;
    CQ_BRANCH if (!disoccluded && !edgeDisoccluded && u_HasPrevDepth == 1 && u_CameraStill == 0 && !((movingNow || movedBefore) && !centerExact))
    {
        vec4 cw = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        cw /= cw.w;
        vec4 cp = u_PrevViewProj * cw;
        vec2 cNow = v_UV - u_JitterUV;
        vec2 cPrevUV = cp.xy / cp.w * 0.5 + 0.5;
        float cPrevW = cp.w;
        CQ_BRANCH if (u_HasVelocity == 1)
        {
            vec4 ov = texelFetch(u_Velocity, clamp(ivec2(v_UV * vec2(textureSize(u_Velocity, 0))), ivec2(0), textureSize(u_Velocity, 0) - 1), 0);
            CQ_BRANCH if (ov.x < 5000.0)
            {
                cPrevUV = cNow - ov.xy;
                cPrevW = ViewW(centerDepth);
            }
        }
        // In a sky pixel, if the occluder is still beside it (as far as the nearest surface within ±2 pixels: the far wall itself)
        // it must shift at least 3 pixels: while running, head bob made the sky row above the far wall count as a disocclusion and
        // flicker for a frame. When running out from behind a wall the wall in front shifts by 5-12 pixels per frame
        float occW = 1e9;
        float shiftPx = cp.w > 0.0 ? RevealShift(cNow, cPrevUV, cPrevW, occW) : -1.0;
        bool occluderAdjacent = centerDepth >= 1.0 && occW >= nearW * 0.85 - 0.05;
        revealedPD = shiftPx >= (occluderAdjacent ? 3.0 : 1.5);
    }
    CQ_BRANCH if (revealedPD)
    {
        float cwv = ViewW(centerDepth);
        vec3 sMin = vec3(1e9), sMax = vec3(-1e9);
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            float sd = SampleDepth(k);
            bool same = centerDepth >= 1.0 ? sd >= 1.0 : (sd < 1.0 && abs(ViewW(sd) - cwv) < 0.05 * cwv + 0.02);
            CQ_BRANCH if (same)
            {
                sMin = min(sMin, SampleYCoCg(k));
                sMax = max(sMax, SampleYCoCg(k));
            }
        }
        history = clamp(rawHistory, sMin, sMax);
        feedback = min(feedback, 0.25);
    }
    // An edge receding from the sky (336). A sky pixel's history is taken from the same place with the sky's velocity: while walking
    // sideways, when the edge of a slowing / turning cube (or a target board moving 0.8 pixels per frame) receded relative to the pixel,
    // the sky pixels there carried the edge's dark colour in their history. The neighbourhood box is sky too, but the row-to-row
    // changing brightness of the cloud dome widened the box, and the dark history stayed at the box's lower bound and left a dotted dark
    // line 1-3 pixels beside the silhouette and a square-shaped trail behind the board (none with SSAA). The surface share of the
    // history is the accumulated coverage of 356 (it accumulates with the same weight as the colour). The surface's motion is found from
    // the previous frame's depth (the nearest surface point at the history's place is projected into this frame); the surface share that
    // should be in this pixel NOW is the accumulated coverage at the place the surface came from with that motion. If the history's
    // share is clearly larger, the excess is from the departing surface. Since the coverage is accumulated it resists the jitter: the
    // incoming share of a horizontal edge sliding along itself (the top of the far wall, the top edge of the middle cube) equals the
    // outgoing one; a thin post / wire the jitter missed this frame keeps its share in place (or at the place it came to with its
    // motion)
    bool skyLeft = false;       // the 3x3 is fully sky and no surface comes: the history is dropped (this frame's sky)
    bool skyEdgeLeft = false;   // there is an excess share but a little surface share will come too (the tip of the edge): the history renews faster
    bool allSkyNow = closestDepth >= 0.99999;   // (the 3x3's nearest depth)
    // Only a pixel whose history is taken with the sky's velocity (the whole 3x3 is sky). If there is a surface in the 3x3 the
    // history is taken with that surface's velocity, and the surface's share comes along with it anyway (the pixel of an advancing
    // edge); looked at with another surface's (the wall behind's) velocity a fake excess share came out, and the edge pixel
    // lightened by 40 levels
    // The 2-pixel strip at the screen edge is outside: the 3x3 and the previous frame's 3x3 are clamped (repeated) samples at the
    // edge, and while walking sideways the sky pixels above a wall entering from the left darkened by 30 levels
    const bool inside = all(greaterThanEqual(v_UV, 2.0 * u_Texel)) && all(lessThanEqual(v_UV, 1.0 - 2.0 * u_Texel));
    // The pixel of the disocclusion paths (disocclusion at an edge, disocclusion from the previous depth) too: they clip the history
    // and keep it at 0.25-0.6 weight, and dirt stayed in the cloud dome's wide box (a short dotted line to the right of the upper
    // cube with EQAA)
    CQ_BRANCH if (allSkyNow && inside && u_HasPrevDepth == 1 && u_HasCoverageHistory == 1 && u_CameraStill == 0 && !movingNow
        && !movedBefore && !skyRevealed)
    {
        const float coverageHist = texture(u_CoverageHistory, prevUV).r;
        CQ_BRANCH if (coverageHist > 0.05)
        {
            ivec2 psz = textureSize(u_PrevDepth, 0);
            vec2 hpx = prevUV * vec2(psz);
            ivec2 pc = clamp(ivec2(floor(hpx)), ivec2(0), psz - 1);
            float nearestPrev = 1e9;
            vec2 motion = vec2(0.0);
            bool surface = false;
            CQ_LOOP for (int j = -1; j <= 1 * cqLoopOne; ++j)
            CQ_LOOP for (int i = -1; i <= 1 * cqLoopOne; ++i)
            {
                ivec2 t = clamp(pc + ivec2(i, j), ivec2(0), psz - 1);
                float d = CQ_SCENE_DEPTH(texelFetch(u_PrevDepth, t, 0).r);
                CQ_BRANCH if (d >= 0.99999)
                    continue;
                float dPrev = length(vec2(t) + 0.5 - hpx);
                CQ_BRANCH if (dPrev >= nearestPrev)
                    continue;
                vec2 tuv = (vec2(t) + 0.5) / vec2(psz);
                vec4 q = u_PrevInvViewProj * vec4(tuv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
                q /= q.w;
                vec4 qn = u_ViewProjNow * q;
                CQ_BRANCH if (qn.w <= 0.0)
                    continue;
                nearestPrev = dPrev;
                motion = qn.xy / qn.w * 0.5 + 0.5 - tuv;   // the surface point's motion on screen (uv)
                surface = true;
            }
            CQ_BRANCH if (surface)
            {
                const float arriving = texture(u_CoverageHistory, clamp(v_UV - motion, vec2(0.0), vec2(1.0))).r;
                const float excess = coverageHist - arriving;
                // 336 (residual): an excess share of 2 % is enough (a moving cube's edge sweeping a sky pixel leaves a few levels of its colour in
                // the history, which sat as dotted dark columns beside the edge for several frames); the dropped history is this frame's clean sky
                skyLeft = excess >= 0.02 && arriving < 0.03;
                skyEdgeLeft = !skyLeft && excess >= 0.04;
            }
        }
    }
    // While closing in (right click + Shift+W, zooming with the wheel) the history is lower resolution than this frame: the
    // previous frames saw the object smaller (in fewer pixels), and the history resampled with magnification does not contain
    // that detail. Blended with 0.85-0.96 weight the cubes blurred, a speckled / blocky pattern came up on the faces, and the
    // gaps thickened and opened up (whitened), sharpening when stopping (Unreal TSR also lowers the sample count of a magnified
    // history). The history weight drops with the magnification ratio: the mean magnification of the blended history does not
    // exceed ~12 %. In a slow approach (distant thin gaps, growth < 1 %) it does not change
    CQ_BRANCH if (magnify > 0.0 && !restart)
        feedback = min(feedback, HistoryKept(magnify, kGrowthTAA));
    feedback *= 1.0 - shadowReset;
    // History age (like the per-pixel sample count in Unreal TSR / FSR 2): in a pixel whose history was just rejected (disoccluded) an
    // equal-weight accumulation for the first 16 frames (1/2, 1/3 ... 1/16), while moving too. When coming out from behind a wall, the newly
    // visible top and bottom edges of the far wall in front started from their first (stepped) frame, and in motion with 0.96-0.98 weight
    // that frame still had a 55 % share 30 frames later: the edge stayed stair-stepped / wavy for a long time, clearing up only when
    // stopping (with the re-accumulation). This way it settles to its still quality in 10-15 frames
    // 328: TSAA goes back and forth between two positions: the history is complete with two samples. The equal-weight accumulation (1/2,
    // 1/3, 1/4 ...) shifted toward the last sample by (A - B) / 2n on the odd frames in an A, B, A, B sequence, and in the first frames
    // after Play the edges flickered back and forth while fading (1.5 % of the edge pixels by more than 8 levels in 5 frames); after the
    // second sample the normal feedback
    CQ_BRANCH if (ageBefore < 16.0)
        feedback = min(feedback, u_Variant == 1 ? (ageBefore >= 2.0 ? 1.0 : ageBefore / (ageBefore + 1.0)) : ageBefore / (ageBefore + 1.0));
    CQ_BRANCH if (replacedNow || vacated || skyLeft)
        feedback = 0.0;
    // If a surface share will come (the tip of the edge was missed this frame with the jitter) the history
    // is not dropped, it renews faster
    CQ_BRANCH if (skyEdgeLeft)
        feedback = min(feedback, 0.5);
    // The age is reset only on a real disocclusion (and on a newly appearing sprite, where an object left) (in a sky pixel the
    // ±2-pixel condition above is inside the edge disocclusion)
    // skyLeft does not reset the age: this frame's sky (the whole 3x3 is sky) becomes a clean history and accumulates with the normal
    // weight in the following frames. When the age was reset the jittered frames of a partial horizontal edge (the top edge of the
    // middle cube) showed with 1/2, 1/3 shares and left dark dots in the sky row right above
    bool historyOccluder = disoccluded || edgeDisoccluded || revealedPD || replacedNow || vacated;
    // A moving object stopped (309): there was a moving object here last frame, none this frame. Throughout the motion the object's
    // pixels were clipped tightly, so its edges were stair-stepped; when it stopped, the calm / settled path kept this state at 98-98.5
    // % weight, and the edges of a cube dragged and released stayed stair-stepped for about a second. The age starts from 1: in the
    // following frames new samples accumulate with equal weights (1/2, 1/3 ...), and the edge softens in ~16 frames (as when the camera
    // stops)
    const bool objectStopped = movedBefore && !movingNow;
    float ageNow = (historyOccluder || objectStopped) ? 1.0 : min(ageBefore + 1.0, 16.0);
    // The flicker hold in TSAA / TSSAA too: detail thinner than a pixel (the gaps between cubes, a distant step) is drawn only in
    // some frames of the jitter; the short accumulation and the standard clipping erased it in the missed frames and made it blink
    // while walking, and even opened the gap while standing. Only a pixel whose history stays inside the box one frame and outside
    // the next (blinking) is held without clipping
    CQ_BRANCH if ((u_Variant == 1 || u_Variant == 2) && hold && !replacedNow && !vacated && !skyLeft)
    {
        history = rawHistory;
        feedback = max(feedback, u_Variant == 2 ? 0.96 : 0.9);
    }
    // A sky pixel whose history was dropped takes this frame's unjittered value: the whole 3x3 is sky (smooth), and the samples are at
    // positions shifted by the jitter; the value at the pixel centre is found bilinearly from four samples. A single jittered frame
    // deviated by a few levels in the dense bands of the cloud dome near the horizon (20-30 levels from row to row) and stayed like a dot
    // among the accumulated neighbours
    CQ_BRANCH if (skyLeft)
    {
        vec2 sp = v_UV / u_Texel + jitterPx - 0.5;
        ivec2 sb = ivec2(floor(sp));
        vec2 sf = sp - vec2(sb);
        ivec2 smax = textureSize(u_Current, 0) - 1;
        vec3 s00 = Compress(max(texelFetch(u_Current, clamp(sb, ivec2(0), smax), 0).rgb, vec3(0.0)));
        vec3 s10 = Compress(max(texelFetch(u_Current, clamp(sb + ivec2(1, 0), ivec2(0), smax), 0).rgb, vec3(0.0)));
        vec3 s01 = Compress(max(texelFetch(u_Current, clamp(sb + ivec2(0, 1), ivec2(0), smax), 0).rgb, vec3(0.0)));
        vec3 s11 = Compress(max(texelFetch(u_Current, clamp(sb + ivec2(1, 1), ivec2(0), smax), 0).rgb, vec3(0.0)));
        vec3 sky = mix(mix(s00, s10, sf.x), mix(s01, s11, sf.x), sf.y);
        CQ_BRANCH if (!any(isnan(sky)))
            current = sky;
    }
    // 368: an edit (a deleted cube restored with Ctrl+Z) changed this pixel's neighbourhood, e.g. the cube's shadow line on the wall top:
    // the settled path kept the history of the scene without the cube at 0.96-0.985 and the line came back over half a second. In the
    // first draw of the edit warm-up the changed pixels (3x3 mean off its smoothed value by more than ~4 levels) restart with this
    // sample (still age 0), the following draws average equally (k - 1) / k; the restarted pixels are the ones whose still age is k - 1
    // (the others are at 31). The warm-up draws are not shown: the first shown frame is the mean of the whole jitter cycle
    // (not in the short programs: u_EditRestart is 0 there, and the compiler made an infinite constant of the division, which WebGPU does not have)
#ifndef CQ_TAA_QUIET
    CQ_BRANCH if (u_EditRestart > 0 && stillness > 0.99)
    {
        bool editPixel = u_EditRestart == 1 ? abs(meanY - meanBefore) > 0.015 : abs(stillAge - float(u_EditRestart - 1)) < 0.5;
        CQ_BRANCH if (editPixel)
        {
            history = rawHistory;
            feedback = u_EditRestart == 1 ? 0.0 : float(u_EditRestart - 1) / float(u_EditRestart);
            CQ_BRANCH if (u_EditRestart == 1)
                stillAge = 0.0;
        }
    }
#endif
    // OWN-3: a pixel with a sample of a moving object whose exact motion is under half a pixel a frame (the arms' and the pistol's idle sway,
    // ~0.3 pixels a frame): its history is reprojected with that exact motion and keeps at least 0.9 of its weight. Next to their outline the
    // object is in the 3x3 in some jitter frames and not in others; on the moving path the low weight showed that frame's jittered sample, and
    // such pixels changed by 18-25 levels in a 16-frame pattern (viewmodel_idle_edges: 783 -> 605 changes)
    CQ_BRANCH if (movingNow && hasObjectVelocity && objectVelocity.z > 0.75 && length(objectVelocity.xy / u_Texel) < 0.5 && !freezeHistory)
        feedback = max(feedback, 0.9);
    CQ_BRANCH if (shadowCarried)
        feedback = max(feedback, 0.95);
    vec3 frameColour = RGBToYCoCg(current);
    // (CQ_SMALL_FRAMES, ShaderCompiler.cpp: a software device that cannot run a program this big; there a gap is resolved like every other pixel)
#if (!defined(CQ_TAA_CAMERA_STILL) || !CQ_TAA_CAMERA_STILL) && !defined(CQ_SMALL_FRAMES)
    CQ_BRANCH if (u_CameraStill == 0 && u_HasCoverageHistory == 1 && u_HistoryValid == 1 && u_HistoryCarry == 0 && u_Variant == 0 && closestDepth < 1.0 && !hasObjectVelocity && !movingNow && !movedBefore
        && !offsetBand)
    {
        // (against the sky, or beside a moving object, the axis samples were not looked at: what lies behind still ends the record of a gap at an edge)
        float gapW = GapW(closestDepth);
        gapSeen = gapSeen == 0 && GapW(farDepth) > GapLimit(gapW) ? -1 : gapSeen;
        vec3 gapStore = vec3(0.0);
        vec4 gapBefore = texture(u_CoverageHistory, prevUV);
        bool known = gapBefore.a > 0.25 && gapBefore.g < 0.01;   // (g: a stored sub-pixel offset, another use of these channels)
        CQ_BRANCH if (gapSeen <= 0 && known && GapWide(gapW))
            gapStore = vec3(0.0, 1.0, min(gapBefore.a + 1.0, 32.0));
        else if (ageBefore > 3.0 && !historyOccluder && !nearMovingShadow && !shadowChanged && !shadowShift && !shadowCarried
                 && ((gapSeen > 0 && gapBefore.g < 0.01) || (known && (gapSeen == 0 || GapGoesOn(gapSeen == -1, gapW)))))
            ResolveGap(prevUV, SeenBehind(gapW), gapSlide, rawHistory, frameColour, history, feedback, gapStore);
        CoverageOut.gba = gapStore;
    }
#endif
#if (!defined(CQ_TAA_CAMERA_STILL) || CQ_TAA_CAMERA_STILL) && !defined(CQ_SMALL_FRAMES)
    // A standing camera keeps the record as the motion left it: from the first frame it moves again the gap is known. (Measured on while it stood, the programs differed: the one near moving objects has no
    // register left for that, and the first frames of the next motion showed it)
    CQ_BRANCH if (u_CameraStill == 1 && u_HasCoverageHistory == 1 && closestDepth < 1.0 && !hasObjectVelocity && !movingNow && !movedBefore && !offsetBand)
    {
        vec4 gapBefore = texture(u_CoverageHistory, v_UV);
        bool known = gapBefore.a > 0.5 && gapBefore.g < 0.5;
        CQ_BRANCH if (restart && known)
            feedback = max(feedback, 0.95);
        CoverageOut.ba = known ? gapBefore.ba : vec2(0.0);
    }
#endif
    vec3 result = mix(frameColour, history, feedback);
    // 356: the coverage with the same weight as the colour (its history from the same place)
    CQ_BRANCH if (u_HasCoverageHistory == 1)
        CoverageOut = vec4(mix(coverageNow, texture(u_CoverageHistory, prevUV).r, feedback), CoverageOut.gba);
    // State x: the motion share (0..1, the last pass FXAA with TAA + FXAA) + 2 x a pixel whose history was rejected (newly disoccluded /
    // its surface changed): TAA has only this frame there, it would stay stepped; the last pass applies FXAA only to these pixels
    // The last pass FXAA in the first two frames of a disoccluded pixel (the history is only 1-2 frames yet: the step is not fully
    // closed by accumulation)
    // 309: the pixels of a moving object without an exact history (its edge: the 3x3's nearest sample is the static ground in front of
    // it, where it left) are clipped tightly, and only this jittered frame of TAA stays there too: the edges of a dragged cube were
    // stair-stepped every frame. Like Unreal TSR's spatial anti-aliasing on rejected history, these pixels also enter the last pass's
    // FXAA / SMAA
    bool movingReject = (movingNow || movedBefore) && !centerExact;
    // State y's shadow value: a running mean where the thin shadow is kept through the frames that missed it (above), this frame's otherwise.
    // At least 0.05 a frame toward the light: the state is a half float with the age in it (steps of 0.03), a smaller step would be rounded away
    float shadowKept = shadowNow;
    CQ_BRANCH if (shadowCarried || (shadowStanding && !historyOccluder))
        shadowKept = shadowNow > shadowBefore ? min(shadowNow, max(mix(shadowBefore, shadowNow, 0.25), shadowBefore + 0.05)) : mix(shadowBefore, shadowNow, 0.25);
    StateOut = vec4(((hold || silhouetteSlow) ? 0.0 : clamp((speed - 0.5) / 4.0, 0.0, 1.0)) + ((disoccluded || edgeDisoccluded || ageNow <= 2.0 || movingReject) ? 2.0 : 0.0), min(shadowKept, 0.99) + 2.0 * ageNow, stillAge + 32.0 * (2.0 * flicker + (outsideNow ? 1.0 : 0.0)), clamp(meanOut, 0.0, 0.999) + 2.0 * blurAge);
    // A brightness limit: the result cannot exceed the brightest (compressed) value in this frame's 3x3 and in the history.
    // When the clipped history went back to RGB the compressed brightness could approach 1, and Expand magnified it hundreds
    // of times: a single pixel turned into a white round blotch with bloom, and if large into a momentary full-screen
    // whiteness
    vec3 outRGB = max(YCoCgToRGB(result), vec3(0.0));
    float capL = min(max(maxCurL, Luminance(max(YCoCgToRGB(rawHistory), vec3(0.0)))), 0.995);
    float outL = Luminance(outRGB);
    CQ_BRANCH if (outL > capL)
        outRGB *= capL / max(outL, 1e-6);
    FragColor = vec4(Expand(outRGB), outAlpha);
    DisplayOut = FragColor;
    CQ_BRANCH if (offsetBand)
    {
        // Shown: the history sampled once at this pixel's own place (its content's previous place minus the stored offset there), with the
        // same correction the clipping made to the kept history, blended with this frame's samples filtered at the pixel
        vec3 shownHist = RGBToYCoCg(Compress(SampleHistory(v_UV - velocity - (ofsOwn ? offsetPrev : vec2(0.0)) * u_Texel))) + (shadowCarried ? vec3(0.0) : history - rawHistory);
        vec3 shown = max(YCoCgToRGB(mix(RGBToYCoCg(currentAtPixel), shownHist, feedback)), vec3(0.0));
        float shownL = Luminance(shown);
        CQ_BRANCH if (shownL > capL)
            shown *= capL / max(shownL, 1e-6);
        DisplayOut = vec4(Expand(shown), outAlpha);
    }
    CQ_BRANCH if (freezeHistory)
    {
        // The surface behind is written into the history; the state counters (stillness age, flicker, age) stay as
        // in the last frame
        FragColor = vec4(healed ? healColor : historyBeforeLight, outAlpha);
        StateOut = (healed && !healSelf) ? vec4(0.0, min(shadowNow, 0.99) + 2.0, 0.0, healStateW) : vec4(0.0, stateBefore.yzw);
        // Shown: the history + the smoke's low-frequency contribution (the 3x3 mean difference); the broken lines of the jittered frame
        // do not show under the smoke. In a dense smoke and spark core, in a light-change frame, this frame directly. In a pixel with
        // only a flash the normal result above is shown (the history scaled to the light)
        CQ_BRANCH if (reactiveNow > 0.003)
        {
            // 398: the history's mean is taken where this frame's samples were in the previous frame (bilinear, as for the 358 silhouette
            // below), not at the history's own texels: the jittered samples missed a sub-pixel gap in some frames, their 3x3 mean was
            // lighter than the texels' and the difference was added as "smoke". The gaps between the cubes next to the sight faded to
            // 0.67 of their darkness and blinked for the ~20 frames of a shot's smoke while aiming
            vec3 histBox = vec3(0.0);
            vec2 smokeFoot = v_UV - u_JitterUV - velocity;
            CQ_LOOP for (int y = -1; y <= 1 * cqLoopOne; ++y)
            CQ_LOOP for (int x = -1; x <= 1 * cqLoopOne; ++x)
                histBox += RGBToYCoCg(Compress(max(texture(u_History, smokeFoot + vec2(x, y) * u_Texel).rgb, vec3(0.0))));
            // In the flash frame too (398; before only for pixels that see the sky): showing the raw jittered frame there cut the gaps
            // between the cubes for that frame. The flame and the sparks themselves have a high reactive value and are shown as they are
            float showCurrent = smoothstep(0.3, 0.8, reactiveNow);
            vec3 base = rawHistory, curMean = boxMean, histMean = histBox / 9.0;
            CQ_BRANCH if (healed)
            {
                // In a repaired pixel the base is the source texel, and the smoke's contribution only from the samples of the same
                // surface (marked history texels carry the colour of the weapon / the other surface; if they entered the mean the
                // pixel would become a light or dark patch)
                base = RGBToYCoCg(Compress(healColor));
                float tol = 0.03 * prevClip.w + 0.02, cw = ViewW(centerDepth);
                vec3 hs = vec3(0.0), cs = vec3(0.0);
                float hc = 0.0, cc = 0.0;
                CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
                {
                    vec4 tv = texelFetch(u_History, clamp(hn + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), histSize - 1), 0);
                    CQ_BRANCH if (tv.a > 0.0 && abs(tv.a - prevClip.w) < tol)
                    {
                        hs += RGBToYCoCg(Compress(max(tv.rgb, vec3(0.0))));
                        hc += 1.0;
                    }
                    CQ_BRANCH if (SampleDepth(k) < 1.0 && abs(ViewW(SampleDepth(k)) - cw) < 0.03 * cw + 0.02)
                    {
                        cs += SampleYCoCg(k);
                        cc += 1.0;
                    }
                }
                CQ_BRANCH if (hc > 0.0 && cc > 0.0)
                {
                    histMean = hs / hc;
                    curMean = cs / cc;
                }
            }
            vec3 shown = max(YCoCgToRGB(mix(base + curMean - histMean, RGBToYCoCg(current), showCurrent)), vec3(0.0));
            float shownL = Luminance(shown);
            CQ_BRANCH if (shownL > 0.995)
                shown *= 0.995 / shownL;
            DisplayOut = vec4(Expand(shown), outAlpha);
        }
        else CQ_BRANCH if (farDepth >= 1.0 || ViewW(farDepth) > closestW * 1.05 + 0.05)
        {
            // 358: a silhouette pixel (sky or a much farther surface in its 3x3: the beam's edge against the sky) whose history is kept
            // during the muzzle flash shows its kept history + the light's low-frequency change (this frame's 3x3 mean - the history's 3x3
            // mean where this frame's samples were in the previous frame), as TAAU does. The light-mapped result fitted each pixel's mapping
            // to its own jittered neighbourhood: the edge copied the jittered frame's steps and looked dashed in the frames of the flash
            vec3 histBox = vec3(0.0);
            vec2 foot = v_UV - u_JitterUV - velocity;
            CQ_LOOP for (int y = -1; y <= 1 * cqLoopOne; ++y)
            CQ_LOOP for (int x = -1; x <= 1 * cqLoopOne; ++x)
                histBox += RGBToYCoCg(Compress(max(texture(u_History, foot + vec2(x, y) * u_Texel).rgb, vec3(0.0))));
            vec3 shown = max(YCoCgToRGB(RGBToYCoCg(Compress(historyBeforeLight)) + boxMean - histBox / 9.0), vec3(0.0));
            float shownL = Luminance(shown);
            CQ_BRANCH if (shownL > 0.995)
                shown *= 0.995 / shownL;
            DisplayOut = vec4(Expand(shown), outAlpha);
        }
    }
    DisplayOut = WithTranslucency(DisplayOut);
    CQ_BRANCH if (u_Debug == 1)
    {
        // Red: a moving object / where it left, orange: a moving shadow, green: settled static, cyan: calm (slowing), blue:
        // trusted wide clipping, yellow: normal clipping (dark yellow: the history was not clipped), magenta: sky, gold: a
        // sun shadow fading at the shadow distance
        vec3 tint;
        CQ_BRANCH if (freezeHistory) tint = vec3(0.75, 0.45, 1.0);   // lilac: a pixel whose history is kept under smoke / sparks
        else CQ_BRANCH if ((movingNow || movedBefore) && !centerExact)
            tint = movingWhy == 1 ? vec3(1.0, 0.0, 0.0) : movingWhy == 2 ? vec3(0.5, 0.0, 0.0) : movingWhy == 3 ? vec3(1.0, 0.4, 0.6) : movingWhy == 4 ? vec3(0.6, 0.0, 1.0) : vec3(0.45, 0.25, 0.1);
        else CQ_BRANCH if (vacated) tint = vec3(1.0, 0.4, 0.6);   // pink: around where an object left (the history was dropped)
        else CQ_BRANCH if (skyLeft) tint = vec3(0.3, 1.0, 0.3);   // light green: sky a surface receded from (336, the history was dropped)
        else CQ_BRANCH if (skyEdgeLeft) tint = vec3(0.6, 1.0, 0.3);   // yellowish green: sky a surface receded from beside a remaining edge (clipped)
        else CQ_BRANCH if (shadowChanged) tint = vec3(1.0, 0.5, 0.0);
        else CQ_BRANCH if (shadowShift) tint = vec3(1.0, 0.8, 0.0);   // gold: fading at the shadow distance, the history is not held
        else CQ_BRANCH if (settled) tint = vec3(0.0, 1.0, 0.0);
        else CQ_BRANCH if (hold) tint = vec3(0.5, 1.0, 0.6);
        else CQ_BRANCH if (calm) tint = vec3(0.0, 1.0, 1.0);
        else CQ_BRANCH if (trust > 0.5) tint = vec3(0.1, 0.3, 1.0) * (maxUnit > 1.0 ? 1.0 : 0.55);
        else CQ_BRANCH if (centerDepth >= 1.0) tint = vec3(1.0, 0.0, 1.0) * (maxUnit > 1.0 ? 1.0 : 0.55);
        else tint = vec3(1.0, 1.0, 0.0) * (maxUnit > 1.0 ? 1.0 : 0.55);
        DebugOut = DebugColor(YCoCgToRGB(result), tint, 1.0);
    }
}

#if (defined(CQ_TAA_CHECK) && !defined(CQ_TAA_STILL_SHORT)) || defined(CQ_TAA_REACTIVE)
uniform int u_RegionValue;   // (TAARegionVertex.glsl)
#endif
#ifdef CQ_TAA_REACTIVE
// The coverage of water or a moving transparent object, as in ResolveTAA: the largest of the 3x3
float ReactiveNow()
{
    ivec2 last = textureSize(u_Reactive, 0) - 1, at = clamp(ivec2(v_UV * vec2(last + 1)), ivec2(0), last);
    float r = 0.0;
    for (int k = 0; k < 9 * cqLoopOne; ++k)
        r = max(r, texelFetch(u_Reactive, clamp(at + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), last), 0).r);
    return r;
}
#endif
#if defined(CQ_TAA_REACTIVE) && !defined(CQ_TAA_PLAIN) && !CQ_TAA_CAMERA_STILL
// In a region TAAMovePlainReactive.cqsh has drawn: a covered pixel whose history does not show the surface behind (it has just come into view). That program
// has no path for it (a hair stricter than its own test: such a pixel may be drawn again without need, never the other way round)
bool LeftOver()
{
    cqLoopOne = min(textureSize(u_Depth, 0).x, 1);
    if (ReactiveNow() <= 0.003)
        return false;
    float closestDepth = 1.0;
    vec2 closestUV = v_UV;
    for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        float dep = CQ_SCENE_DEPTH(texture(u_Depth, SampleUV(k)).r);
        if (dep < closestDepth)
        {
            closestDepth = dep;
            closestUV = SampleUV(k);
        }
    }
    bool sky = closestDepth >= 1.0;
    vec2 at = sky ? v_UV : closestUV;
    vec4 world = u_InvViewProj * vec4(at * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
    vec4 prevClip = u_PrevViewProj * (world / world.w);
    vec2 velocity = (at - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
    // (the nearest texel and its neighbours: the short program looks half a pixel further along the surface's slope)
    ivec2 last = textureSize(u_History, 0) - 1, hn = ivec2(floor((v_UV - velocity) * vec2(last + 1)));
    float off = 0.0, least = 1e9;
    for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        float w = abs(texelFetch(u_History, clamp(hn + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), last), 0).a);
        off = max(off, abs(w - prevClip.w));
        least = min(least, w);
    }
    return sky ? least < 0.51 * ViewW(1.0) : off > 0.95 * (0.03 * prevClip.w + 0.02);
}
#endif
#ifdef CQ_TAA_PLAIN
// Liste 1 item 14: the plain pixels of a frame in which the camera moves (TAAMoveRegions.cqsh leaves their 16x16 regions unmarked): no moving object, no stored
// offset and no motion flag of the previous frame in reach, and either only surfaces without a deep step in the 3x3 and two pixels away, or only sky
// (without a surface's share in the history). This is what ResolveTAA comes to for such a pixel, the same arithmetic step by step: whoever changes
// the one changes the other (test taa_plain_same_picture). The history is sampled first, while few values are in use: the whole program needs all of
// its 128 registers (AMD), so its reads wait for each other in only two groups of pixels
// CQ_TAA_REACTIVE: water or a moving transparent object covers some of the pixels; the history of the surface behind it is kept as it is, and what covers it is
// laid over the shown image. g_LeftOver: a covered pixel without such a history, TAAMoveReactive.cqsh draws it afterwards
bool g_LeftOver = false;
void ResolvePlain()
{
    cqLoopOne = min(textureSize(u_Depth, 0).x, 1);   // (see ResolveTAA)
    vec2 jitterPx = u_JitterUV / u_Texel;
    float closestDepth = 1.0, farDepth = 0.0, narrowCoverage = 0.0;
    vec2 closestUV = v_UV, farUV = v_UV;
    ivec2 pix = ivec2(gl_FragCoord.xy), pixLast = textureSize(u_Current, 0) - 1;
    float centerDepth;
    int seen = 0;   // bit k: the sample k lies behind the nearest surface
    {
        // Four gathers hold the nine depths: x, y, z, w are the upper left, upper right, lower right, lower left texel
        vec4 a = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix) * u_Texel, 0)), b = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(1, 0)) * u_Texel, 0));
        vec4 c = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(0, 1)) * u_Texel, 0)), d = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + 1) * u_Texel, 0));
        centerDepth = a.y;
        int nearTap = 4, farTap = 4;
#define CQ_TAP(k, dep) narrowCoverage += dep < 0.99999 ? u_FilterW[k].y : 0.0; if (dep < closestDepth) { closestDepth = dep; nearTap = k; } if (dep > farDepth) { farDepth = dep; farTap = k; }
        CQ_TAP(0, a.w) CQ_TAP(1, a.z) CQ_TAP(2, b.z) CQ_TAP(3, a.x) CQ_TAP(4, a.y) CQ_TAP(5, b.y) CQ_TAP(6, c.x) CQ_TAP(7, c.y) CQ_TAP(8, d.y)
        float limit = GapLimit(GapW(closestDepth));
#define CQ_BEHIND(k, dep) seen |= GapW(dep) > limit ? 1 << k : 0;
        CQ_BEHIND(0, a.w) CQ_BEHIND(1, a.z) CQ_BEHIND(2, b.z) CQ_BEHIND(3, a.x) CQ_BEHIND(4, a.y) CQ_BEHIND(5, b.y) CQ_BEHIND(6, c.x) CQ_BEHIND(7, c.y) CQ_BEHIND(8, d.y)
        closestUV = SampleUV(nearTap);
        farUV = SampleUV(farTap);
    }
    bool sky = closestDepth >= 1.0;
    float closestW = ViewW(closestDepth);
    // The motion on the screen and the view direction's turn
    vec2 velocity;
    vec4 prevClip;
    float viewTurn = 0.0;
    vec4 world;
    if (sky)   // (apart, as in ResolveTAA: the same sums, rounded alike)
    {
        world = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, 1.0, 1.0);
        world /= world.w;
        prevClip = u_PrevViewProj * world;
        velocity = (v_UV - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
    }
    else
    {
        world = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closestDepth * 2.0 - 1.0, 1.0);
        world /= world.w;
        prevClip = u_PrevViewProj * world;
        viewTurn = length(cross(normalize(world.xyz - u_CameraPos), normalize(world.xyz - u_PrevCameraPos)));
        velocity = (closestUV - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
        vec2 rel = (v_UV + u_JitterUV - closestUV) / u_Texel;
        float ownDepth = closestDepth;
        ownDepth += DepthSlope(closestUV, closestDepth, vec2(u_Texel.x, 0.0), rel.x) * rel.x + DepthSlope(closestUV, closestDepth, vec2(0.0, u_Texel.y), rel.y) * rel.y;
        ownDepth = clamp(ownDepth, 0.0, 0.9999999);
        vec4 own = u_InvViewProj * vec4((v_UV + u_JitterUV) * 2.0 - 1.0, ownDepth * 2.0 - 1.0, 1.0);
        vec4 ownPrev = u_PrevViewProj * (own / own.w);
        if (ownPrev.w > 0.0)
            velocity = v_UV - (ownPrev.xy / ownPrev.w * 0.5 + 0.5);
    }
    vec2 prevUV = v_UV - velocity;
    // The history's state there
    ivec2 histSize = textureSize(u_History, 0);
    vec2 hp = prevUV * vec2(histSize) - 0.5;
    ivec2 h0 = clamp(ivec2(floor(hp)), ivec2(0), histSize - 1);
    vec4 corners = abs(textureGather(u_History, (floor(hp) + 1.0) / vec2(histSize), 3));
    ivec2 hn = clamp(ivec2(floor(prevUV * vec2(histSize))), ivec2(0), histSize - 1);
    float storedW = hn.y == h0.y ? (hn.x == h0.x ? corners.w : corners.z) : (hn.x == h0.x ? corners.x : corners.y);
    float fpMaxW = max(max(corners.x, corners.y), max(corners.z, corners.w));
    float farW = ViewW(farDepth);
    float depthOff = abs(storedW - prevClip.w), tol = 0.03 * prevClip.w + 0.02;
    bool sameSurface = !sky && depthOff < tol;
    bool disoccluded = !sky && depthOff > 0.06 * prevClip.w + 0.04 && farW < closestW * 1.05 + 0.05;
    float speed = length(velocity / u_Texel);
    float turnTrust = 1.0 - smoothstep(0.003, 0.006, viewTurn);
    float stillness = (1.0 - clamp(speed / 0.75, 0.0, 1.0)) * turnTrust;
    // This frame's fog against the previous one's
    bool fogChanged = false;
    float fogShare = 1.0;
    if (!sky && CQ_Frame.FogColor.a > 0.5)
    {
        float fogNow = CQ_FogAmountFrom(world.xyz, u_CameraPos), fogPrev = CQ_FogAmountFrom(world.xyz, u_PrevCameraPos);
        fogChanged = fogPrev < 0.98;
        fogShare = (1.0 - fogNow) / (1.0 - fogPrev);
    }
    float zoomRate = 0.0, magnify = 0.0;
    int gapSeen = 0;
    float gapW = GapW(closestDepth);
    bool seesFar = GapW(farDepth) > GapLimit(gapW);
    float gapSlide = 0.0;
    if (!sky && prevClip.w > 0.0)
    {
        float distRatio = prevClip.w / max(closestW, 1e-4) * u_ProjScale;
        zoomRate = abs(distRatio - 1.0);
        magnify = max(distRatio - 1.0, 0.0);
        gapSlide = GapSlide(prevClip);
    }
    // The two depths' motion against each other, and is the nearest surface on both sides (a thin gap)
    float parallaxPx = 0.0;
    if (!sky && farDepth > closestDepth)
    {
        vec4 qb = u_InvViewProj * vec4(farUV * 2.0 - 1.0, farDepth * 2.0 - 1.0, 1.0);
        vec4 pb = u_PrevViewProj * (qb / qb.w);
        parallaxPx = length(((closestUV - (prevClip.xy / prevClip.w * 0.5 + 0.5)) - (farUV - (pb.xy / pb.w * 0.5 + 0.5))) / u_Texel);
    }
    if (parallaxPx >= 0.06 || (!sky && seesFar))
    {
        int near = 0;
        for (int k = 0; k < 8 * cqLoopOne; ++k)
        {
            float ad = AxisDepth(k);
            near |= ad < 1.0 && GapSame(GapW(ad), gapW) ? 1 << k : 0;
        }
        if (((near & 33) != 0 && (near & 18) != 0) || ((near & 132) != 0 && (near & 72) != 0))
        {
            parallaxPx = 0.0;
            gapSeen = GapBetween(near, GapSame(GapW(centerDepth), gapW), seesFar);
        }
    }
    bool revealedPD = false;
    bool edgeDisoccluded = !disoccluded && prevClip.w > 0.0 && fpMaxW < prevClip.w * 0.85 - 0.05 && (!sky || fpMaxW < 1e9 * 0.85 - 0.05);   // (the sky: only after a turn of tens of degrees in a frame)
    if (!disoccluded && !edgeDisoccluded && u_HasPrevDepth == 1)
    {
        vec4 cw = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        vec4 cp = u_PrevViewProj * (cw / cw.w);
        float occW = 1e9;
        float shiftPx = cp.w > 0.0 ? RevealShift(v_UV - u_JitterUV, cp.xy / cp.w * 0.5 + 0.5, cp.w, occW) : -1.0;
        revealedPD = shiftPx >= (sky && occW >= 1e9 * 0.85 - 0.05 ? 3.0 : 1.5);
    }
    vec3 historyLin = SampleHistory(prevUV);
    if (fogChanged)
        historyLin = max(CQ_Frame.FogColor.rgb + (historyLin - CQ_Frame.FogColor.rgb) * fogShare, vec3(0.0));
#ifdef CQ_TAA_LIGHT
    // A flash: the history is kept as it is (below), its shown copy follows the light
    const vec3 historyBeforeLight = historyLin;
    bool freezeHistory = u_LightingFreeze == 1 && (sky ? storedW > 0.5 * ViewW(1.0) : sameSurface);
    vec3 curLinSum = vec3(0.0);
#endif
#ifdef CQ_TAA_REACTIVE
    const vec3 historyBehind = historyLin;
    float reactiveNow = ReactiveNow();
    bool keepBehind = reactiveNow > 0.003 && (sky ? storedW > 0.5 * ViewW(1.0) : sameSurface);
    g_LeftOver = reactiveNow > 0.003 && !keepBehind;
#endif
    vec3 rawHistory = RGBToYCoCg(Compress(historyLin));
    // Its low frequencies there, where the view direction turns (clipTrust below)
    float depthMatch = 1.0 - smoothstep(tol, 2.0 * tol, depthOff), lowY = 0.0;
    bool readLow = !sky && turnTrust < 1.0 && depthMatch > 0.0;
    if (readLow)
    {
        vec2 ht = u_Texel * 0.75;
        vec3 histLow = 0.25 * (texture(u_History, prevUV + vec2(-ht.x, -ht.y)).rgb + texture(u_History, prevUV + vec2(ht.x, -ht.y)).rgb
                             + texture(u_History, prevUV + vec2(-ht.x, ht.y)).rgb + texture(u_History, prevUV + vec2(ht.x, ht.y)).rgb);
        lowY = RGBToYCoCg(Compress(max(histLow, vec3(0.0)))).x;
    }
    float shadowNow = 1.0;
    if (u_HasShadowMask == 1)
        shadowNow = ShadowMean();
    vec4 stateBefore = texelFetch(u_State, hn, 0);
    float ageBefore = floor(max(stateBefore.y, 0.0) * 0.5 + 1e-3);
    float shadowBefore = stateBefore.y - 2.0 * ageBefore;
    float blurBefore = floor(stateBefore.w * 0.5 + 1e-3);
    float meanBefore = stateBefore.w - 2.0 * blurBefore;
    float zHi = floor(max(stateBefore.z, 0.0) / 32.0 + 1e-3);
    float stillBefore = max(stateBefore.z, 0.0) - 32.0 * zHi;
    float flickerBefore = floor(zHi * 0.5 + 1e-3);
    bool outsideBefore = zHi - 2.0 * flickerBefore > 0.5;
    bool shadowShift = false;
    if (u_HasShadowMask == 1 && u_ShadowFade.y > 0.0 && !sky && (shadowNow < 0.99 || shadowBefore < 0.99))
    {
        vec4 fw = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        float wPrev = (u_PrevViewProj * (fw / fw.w)).w;
        float fadeStart = u_ShadowFade.x - u_ShadowFade.y;
        float fadeNow = clamp((ViewW(centerDepth) - fadeStart) / u_ShadowFade.y, 0.0, 1.0);
        float fadePrev = clamp((wPrev - fadeStart) / u_ShadowFade.y, 0.0, 1.0);
        shadowShift = abs(fadeNow - fadePrev) > 0.01;
    }
    // Within reach of a moving object's shadow or occlusion (TAAMoveNear.cqsh: such regions, without a shadow that only slid): as in ResolveTAA
    bool nearShadow = false, shadowChanged = false;
    float shadowReset = 0.0;
#ifdef CQ_TAA_NEAR
    if (!sky && u_ShadowBoxCount > 0)
    {
        vec4 wp = u_InvViewProj * vec4(v_UV * 2.0 - 1.0, centerDepth * 2.0 - 1.0, 1.0);
        wp /= wp.w;
        vec2 shift;
        nearShadow = u_HasShadowMask == 1 && InMovingShadow(wp.xyz, shift);
        shadowChanged = nearShadow && (shadowNow < 0.9 || shadowBefore < 0.9) && abs(shadowNow - shadowBefore) > 0.12;
        if (shadowChanged)
            shadowReset = smoothstep(0.2, 0.5, abs(shadowNow - shadowBefore));
        if (u_HasAOChange == 1 && !shadowChanged && NearMovingBox(wp.xyz, u_AOReach))
        {
            float aoDelta = abs(texture(u_AONow, v_UV).r - texture(u_AOPrev, prevUV).r);
            shadowChanged = aoDelta > 0.03;
            shadowReset = shadowChanged ? smoothstep(0.03, 0.25, aoDelta) : 0.0;
        }
        if (shadowChanged)
        {
            stillness = 0.0;
            sameSurface = false;
        }
    }
#endif
    // This frame's 3x3
    vec3 m1 = vec3(0.0), m2 = vec3(0.0), nmin = vec3(1e9), nmax = vec3(-1e9), narrowSum = vec3(0.0);
    float maxCurL = 0.0;
    for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        vec3 lin = max(texelFetch(u_Current, clamp(pix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), pixLast), 0).rgb, vec3(0.0));
        vec3 raw = Compress(lin);
        if (isnan(raw.r + raw.g + raw.b))
            raw = vec3(0.0);
#ifdef CQ_TAA_LIGHT
        curLinSum += any(isnan(lin)) ? vec3(0.0) : lin;
#endif
        narrowSum += raw * u_FilterW[k].y;
        vec3 c = RGBToYCoCg(raw);
        m1 += c;
        m2 += c * c;
        nmin = min(nmin, c);
        nmax = max(nmax, c);
        maxCurL = max(maxCurL, Luminance(raw));
    }
    vec3 mean = m1 / 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3(0.0)));
    bool lightChanged = false;
#ifdef CQ_TAA_LIGHT
    if (!sky)
    {
        lightChanged = FollowLight(historyLin, hn, histSize, curLinSum, 0);
        rawHistory = RGBToYCoCg(Compress(historyLin));
        if (lightChanged)
            meanBefore = mean.x;
    }
#endif
    float trust = 0.0, clipTrust = 0.0;
    if (!sky && !shadowShift && !nearShadow && !shadowChanged)
    {
        trust = depthMatch * (1.0 - smoothstep(1.5, 3.0, speed)) * turnTrust;
        float agree = readLow ? 1.0 - smoothstep(0.35, 0.8, abs(lowY - mean.x) / (sigma.x + 0.01)) : 0.0;
        clipTrust = depthMatch * max(turnTrust, agree);
    }
    float wide = max(stillness, clipTrust);
    float gamma = mix(1.25, mix(2.5, 4.0, clipTrust), wide);
    float slide = smoothstep(0.06, 0.25, parallaxPx);
    vec3 lo = mix(max(mean - sigma * gamma, nmin), mean - sigma * gamma, wide);
    vec3 hi = mix(min(mean + sigma * gamma, nmax), mean + sigma * gamma, wide);
    lo = mix(lo, max(lo, nmin), slide);
    hi = mix(hi, min(hi, nmax), slide);
    vec3 center = 0.5 * (hi + lo);
    vec3 extent = max(0.5 * (hi - lo), vec3(1e-5));
    vec3 current = narrowSum / max(u_FilterWSum.y, 1e-4);
    vec3 history = rawHistory;
    vec3 offset = history - center;
    vec3 unit = abs(offset / extent);
    if (max(unit.x, max(unit.y, unit.z)) > 1.0)
    {
        history = clamp(history, center - extent, center + extent);
        if (any(lessThan(YCoCgToRGB(history), vec3(-1e-4))))
        {
            // (against the wide filter's colour: added up only here, 63 pixels in a million)
            vec3 wideSum = vec3(0.0);
            for (int k = 0; k < 9 * cqLoopOne; ++k)
            {
                vec3 raw = Compress(max(texelFetch(u_Current, clamp(pix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), pixLast), 0).rgb, vec3(0.0)));
                wideSum += (isnan(raw.r + raw.g + raw.b) ? vec3(0.0) : raw) * u_FilterW[k].x;
            }
            vec3 clo = center - extent, chi = center + extent, d = RGBToYCoCg(wideSum / max(u_FilterWSum.x, 1e-4)) - rawHistory;
            float t = 0.0;
            for (int c = 0; c < 3 * cqLoopOne; ++c)
            {
                if (rawHistory[c] < clo[c]) t = max(t, (clo[c] - rawHistory[c]) / max(d[c], 1e-6));
                else if (rawHistory[c] > chi[c]) t = max(t, (chi[c] - rawHistory[c]) / min(d[c], -1e-6));
            }
            history = rawHistory + clamp(t, 0.0, 1.0) * d;
        }
    }
    if (sameSurface)
    {
        float stillHold = nearShadow ? 0.0 : stillness * (1.0 - clamp(speed / 0.1, 0.0, 1.0));
        history = clamp(rawHistory, history - vec3(0.2, 0.015, 0.015) * stillHold, history + vec3(0.04, 0.015, 0.015) * stillHold);
    }
    float feedback = clamp(u_Feedback - clamp(speed * 0.01, 0.0, 0.2), 0.5, 0.97);
    feedback = mix(feedback, max(feedback, 0.96), trust);
    float stillAge = stillness > 0.99 ? min(stillBefore + 1.0, 31.0) : 0.0;
    float blurAge = (speed > 1.0 || zoomRate > 0.05) ? 8.0 : (stillAge >= 18.0 ? 0.0 : blurBefore);
    bool restart = stillAge >= 3.0 && blurAge > 0.0;
    float meanY = mean.x;
    bool settled = !nearShadow && stillAge >= 8.0 && stillness > 0.99 && abs(meanY - meanBefore) < 0.12;
    bool calm = !nearShadow && trust > 0.9 && speed < 1.0 && zoomRate < 0.008 && abs(meanY - meanBefore) < 0.08;
    if ((settled || calm) && !shadowChanged)
    {
        vec3 margin = vec3(0.04, 0.02, 0.02) * (1.0 - slide);
        history = clamp(rawHistory, center - extent - margin, center + extent + margin);
    }
    bool outsideNow = any(greaterThan(abs(offset) - extent, vec3(0.01)));
    bool historyValid = sameSurface && !nearShadow && parallaxPx < 0.06;
    float flicker = historyValid ? clamp(flickerBefore - 1.0 + ((outsideNow != outsideBefore && !lightChanged && !shadowShift) ? 6.0 : 0.0), 0.0, 16.0) : 0.0;
    bool brightHold = flicker >= 4.0 && rawHistory.x > center.x + extent.x && u_LightingSince > 30;
    bool hold = historyValid && (flicker >= 8.0 || brightHold) && !restart && viewTurn < 0.008 && !shadowShift;
    bool relit = historyValid && lightChanged && !restart && farW < closestW * 1.02 + 0.02;
    if (hold || relit)
        history = rawHistory;
    bool shadowStanding = u_HasShadowMask == 1 && !nearShadow && !shadowShift && !sky && depthOff < tol && farW < closestW * 1.2 + 0.05;
    if (shadowStanding && !lightChanged && shadowBefore < 0.95 && shadowNow > shadowBefore + 0.06 && rawHistory.x < history.x)
        history = rawHistory;
    float meanOut = (stillAge > 0.0 || trust > 0.5) ? mix(meanBefore, meanY, 0.25) : meanY;
    float accumulate = stillAge >= 31.0 ? (settled ? 0.985 : 0.96) : min(1.0 - 1.0 / (stillAge + 2.0), settled ? 0.985 : 0.96);
    feedback = mix(feedback, stillAge > 0.0 ? accumulate : max(feedback, 0.95), stillness);
    if (calm)
        feedback = max(feedback, 0.98);
    if (hold)
        feedback = max(feedback, 0.96);
    if (relit)
        feedback = max(feedback, 0.98);
    if (restart)
    {
        history = rawHistory;
        float n = stillAge - 2.0;
        feedback = max(n / (n + 1.0), 0.85);
    }
    if (disoccluded)
        feedback = min(feedback, 0.6);
    if (edgeDisoccluded)
    {
        history = clamp(rawHistory, nmin, nmax);
        feedback = min(feedback, 0.25);
    }
    if (revealedPD)
    {
        float cwv = ViewW(centerDepth);
        vec3 sMin = vec3(1e9), sMax = vec3(-1e9);
        for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            float sd = CQ_SCENE_DEPTH(textureLod(u_Depth, SampleUV(k), 0.0).r);   // (another kind of read: the compiler keeps the nine depths of the start otherwise)
            if (sky ? sd >= 1.0 : (sd < 1.0 && abs(ViewW(sd) - cwv) < 0.05 * cwv + 0.02))
            {
                sMin = min(sMin, SampleYCoCg(k));
                sMax = max(sMax, SampleYCoCg(k));
            }
        }
        history = clamp(rawHistory, sMin, sMax);
        feedback = min(feedback, 0.25);
    }
    if (magnify > 0.0 && !restart)
        feedback = min(feedback, HistoryKept(magnify, kGrowthTAA));
    feedback *= 1.0 - shadowReset;
    if (ageBefore < 16.0)
        feedback = min(feedback, ageBefore / (ageBefore + 1.0));
    float ageNow = (disoccluded || edgeDisoccluded || revealedPD) ? 1.0 : min(ageBefore + 1.0, 16.0);
    vec3 frameColour = RGBToYCoCg(current);
    vec3 gapStore = vec3(0.0);
    vec4 coverageBefore = texture(u_CoverageHistory, prevUV);
    // (against the sky, or beside a moving object, the axis samples were not looked at: what lies behind still ends the record of a gap at an edge)
    gapSeen = gapSeen == 0 && seesFar ? -1 : gapSeen;
    bool gapKnown = coverageBefore.a > 0.25 && coverageBefore.g < 0.01;
#if !defined(CQ_SMALL_FRAMES)
    CQ_BRANCH if (gapSeen <= 0 && gapKnown && GapWide(gapW))
        gapStore = vec3(0.0, 1.0, min(coverageBefore.a + 1.0, 32.0));
    else if (((gapSeen > 0 && coverageBefore.g < 0.01) || (gapKnown && (gapSeen == 0 || GapGoesOn(gapSeen == -1, gapW)))) && !sky && ageBefore > 3.0 && !disoccluded && !edgeDisoccluded && !revealedPD && !nearShadow && !shadowChanged && !shadowShift)
        ResolveGap(prevUV, seen, gapSlide, rawHistory, frameColour, history, feedback, gapStore);
#endif
    vec3 result = mix(frameColour, history, feedback);
    CoverageOut = vec4(mix(narrowCoverage / max(u_FilterWSum.y, 1e-4), coverageBefore.r, feedback), gapStore);
    float shadowKept = shadowNow;
    if (shadowStanding && !(disoccluded || edgeDisoccluded || revealedPD))
        shadowKept = shadowNow > shadowBefore ? min(shadowNow, max(mix(shadowBefore, shadowNow, 0.25), shadowBefore + 0.05)) : mix(shadowBefore, shadowNow, 0.25);
    StateOut = vec4((hold ? 0.0 : clamp((speed - 0.5) / 4.0, 0.0, 1.0)) + ((disoccluded || edgeDisoccluded || ageNow <= 2.0) ? 2.0 : 0.0), min(shadowKept, 0.99) + 2.0 * ageNow, stillAge + 32.0 * (2.0 * flicker + (outsideNow ? 1.0 : 0.0)), clamp(meanOut, 0.0, 0.999) + 2.0 * blurAge);
    vec3 outRGB = max(YCoCgToRGB(result), vec3(0.0));
    float capL = min(max(maxCurL, Luminance(max(YCoCgToRGB(rawHistory), vec3(0.0)))), 0.995);
    float outL = Luminance(outRGB);
    if (outL > capL)
        outRGB *= capL / max(outL, 1e-6);
    FragColor = vec4(Expand(outRGB), closestW);
    DisplayOut = FragColor;
#ifdef CQ_TAA_LIGHT
    if (freezeHistory)
    {
        FragColor = vec4(historyBeforeLight, closestW);
        StateOut = vec4(0.0, stateBefore.yzw);
        if (sky || farW > closestW * 1.05 + 0.05)
        {
            // (358, as in ResolveTAA: the kept history + the light's low-frequency change)
            vec3 histBox = vec3(0.0);
            vec2 foot = v_UV - u_JitterUV - velocity;
            for (int k = 0; k < 9 * cqLoopOne; ++k)
                histBox += RGBToYCoCg(Compress(max(texture(u_History, foot + vec2(k % 3 - 1, k / 3 - 1) * u_Texel).rgb, vec3(0.0))));
            vec3 shown = max(YCoCgToRGB(RGBToYCoCg(Compress(historyBeforeLight)) + mean - histBox / 9.0), vec3(0.0));
            float shownL = Luminance(shown);
            if (shownL > 0.995)
                shown *= 0.995 / shownL;
            DisplayOut = vec4(Expand(shown), closestW);
        }
    }
#endif
#ifdef CQ_TAA_REACTIVE
    if (keepBehind)
    {
        // (as in ResolveTAA: the kept history + the low frequencies of what covers it; a dense one as this frame shows it)
        FragColor = vec4(historyBehind, closestW);
        StateOut = vec4(0.0, stateBefore.yzw);
        vec3 histBox = vec3(0.0);
        vec2 foot = v_UV - u_JitterUV - velocity;
        for (int k = 0; k < 9 * cqLoopOne; ++k)
            histBox += RGBToYCoCg(Compress(max(texture(u_History, foot + vec2(k % 3 - 1, k / 3 - 1) * u_Texel).rgb, vec3(0.0))));
        vec3 shown = max(YCoCgToRGB(mix(rawHistory + mean - histBox / 9.0, RGBToYCoCg(current), smoothstep(0.3, 0.8, reactiveNow))), vec3(0.0));
        float shownL = Luminance(shown);
        if (shownL > 0.995)
            shown *= 0.995 / shownL;
        DisplayOut = vec4(Expand(shown), closestW);
    }
#endif
    DisplayOut = WithTranslucency(DisplayOut);
}
#endif

#ifdef CQ_TAA_STILL_SHORT
#include "Include/TAAStillShort.glsl"
#endif

#if defined(CQ_TAA_REGION) && CQ_TAA_REGION == 0 && !defined(CQ_TAA_PLAIN)
uniform sampler2D u_RegionMask;   // TAARegions.cqsh: one texel per 16x16 pixels, 1: a moving object is in reach
#endif

#if defined(CQ_TAA_REGION) && (CQ_TAA_REGION == 1 || defined(CQ_TAA_PLAIN) || defined(CQ_TAA_RECTANGLES))
#define CQ_TAA_BY_REGIONS 1   // drawn with Include/TAARegionVertex.glsl
#include "Include/TAARegionBits.glsl"
#endif

void DrawPixel()
{
#ifdef CQ_TAA_REGION
    v_UV = gl_FragCoord.xy * u_Texel;
#endif
#if defined(CQ_TAA_CHECK) && !defined(CQ_TAA_STILL_SHORT)
    // r.TAAMoveRegions 2: the short form beside the whole one. The history goes on with the whole one's values; shown darker where they agree, magenta where
    // they do not (compared in one program: in two the compiler rounds the same sums differently in the last bit, and an accumulated image carries that on)
    ResolveTAA();
    vec4 colour = FragColor, state = StateOut, coverage = CoverageOut, shown = DisplayOut;
    ResolvePlain();
    bool same = all(lessThanEqual(abs(FragColor - colour), 1e-4 * abs(colour) + 1e-5)) && all(lessThanEqual(abs(StateOut - state), 1e-4 * abs(state) + 1e-5))
                && all(lessThanEqual(abs(CoverageOut - coverage), vec4(1e-4)));
#ifdef CQ_TAA_REACTIVE
    // (the shown image is another one than the history here)
    same = g_LeftOver || (same && all(lessThanEqual(abs(DisplayOut - shown), 1e-3 * abs(shown) + 1e-4)));
#endif
    FragColor = colour;
    StateOut = state;
    CoverageOut = coverage;
    // (near a moving object a little green, under water or a moving transparent object a little blue: which of the short programs draws there)
    DisplayOut = same ? vec4(shown.rgb * (u_RegionValue == 1 ? vec3(0.15, 0.35, 0.15) : u_RegionValue == 6 ? vec3(0.15, 0.15, 0.35) : vec3(0.25)), shown.a) : vec4(1.0, 0.0, 1.0, shown.a);
#elif defined(CQ_TAA_PLAIN)
    ResolvePlain();   // (drawn over its regions only: Include/TAARegionVertex.glsl)
#elif defined(CQ_TAA_REACTIVE) && !CQ_TAA_CAMERA_STILL
    if (u_RegionValue == 6 && !LeftOver())
        discard;
    else
        ResolveTAA();
#else
#if defined(CQ_TAA_REGION) && CQ_TAA_REGION == 0
    // The whole program draws this region (the resolve in the else: Direct3D's discard alone does not end the program)
    if (texelFetch(u_RegionMask, ivec2(gl_FragCoord.xy) / 16, 0).r > 0.5)   // (also set in the full program's regions)
        discard;
    else
#endif
#if defined(CQ_TAA_STILL_SHORT) && defined(CQ_TAA_CHECK)
    {
        // r.TAARegions 2: the same for the still camera's short form (Include/TAAStillShort.glsl)
        g_Middle = SampleYCoCg(4);
        ResolveTAA();
        vec4 colour = FragColor, state = StateOut, coverage = CoverageOut, shown = DisplayOut;
        ResolveStill();
        bool same = all(lessThanEqual(abs(FragColor - colour), 1e-4 * abs(colour) + 1e-5)) && all(lessThanEqual(abs(StateOut - state), 1e-4 * abs(state) + 1e-5))
                    && all(lessThanEqual(abs(CoverageOut - coverage), vec4(1e-4)));
        FragColor = colour;
        StateOut = state;
        CoverageOut = coverage;
        DisplayOut = same ? vec4(shown.rgb * 0.25, shown.a) : vec4(1.0, 0.0, 1.0, shown.a);
    }
#elif defined(CQ_TAA_STILL_SHORT)
        ResolveStill();
#else
        ResolveTAA();
#endif
#endif
}

void main()
{
#ifdef CQ_TAA_BY_REGIONS
    if (CQ_OtherRegion())
        discard;
    else   // (Direct3D's discard alone does not end the program)
#endif
    {
        DrawPixel();
        FragColor.rgb = NearestHalf(max(FragColor.rgb, vec3(0.0)));
    }
}
