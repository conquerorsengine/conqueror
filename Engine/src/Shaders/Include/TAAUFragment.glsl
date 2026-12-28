#include "Include/SceneDepth.glsl"
// TAAU (TAA + NIS / FSR 1 / CAS ...): the fragment stage of TAAU.cqsh, TAAUStill.cqsh and TAAUMove.cqsh
// Several programs of this file draw parts of the same frame: the same formula has to give the same last digit in all of them, so Direct3D's compiler (FXC)
// must not reorder the arithmetic. The name of the output tells it (DxShaderTranslate.cpp): the source is written anew on the way there, a #define, a
// comment or an unused constant does not arrive
#define FragColor FragColorExact
layout(location = 0) out vec4 FragColor;
// OWN-1: loop bounds are n * cqLoopOne, 1 in every frame but not known to the compiler: unrolled, a loop starts all its texture reads at once and TAAU
// needed all 256 vector registers (one wave per SIMD, nothing hides the reads' latency). A texture's size (set in main) instead of a uniform: radeonsi
// also makes a variant of a program with the uniforms of loop bounds and ifs replaced by their values, and unrolled the loops there
int cqLoopOne = 1;
// Direct3D (the translation layers DxGL / D12GL, CQ_EXPLICIT_LOD 1): every texture() of this file reads LOD 0 explicitly. The HLSL compiler (FXC) has to
// unroll a loop that holds a read needing derivatives and cannot do it when the bound is a uniform (error X3511 on Windows in 0.58.0: the TAA
// shaders did not link). The textures read here are render targets without mip levels, so the result is the same
#ifdef CQ_EXPLICIT_LOD
#define texture(s, uv) textureLod(s, uv, 0.0)
#endif
#include "Include/GatherCompat.glsl"
#include "Include/HistoryGrowth.glsl"
// Liste 1 item 8: the slots in the order of how often they are bound (PostProcess.cpp binds every slot below the highest one it needs: no
// empty draw buffer below a bound one; with radeonsi from Mesa 26.1 the outputs after an empty slot were lost)
layout(location = 1) out float ShadowOut; // the 3x3's sun shadow + 2 in a moving shadow volume (0: none; bound in frames with one)
layout(location = 2) out vec4 DisplayOut; // 338: the colour shown in a light-frozen frame (separate from the history; not bound in other frames)
layout(location = 3) out vec4 DebugOut;   // r.TAADebug: the pixel's history path as a colour (not written into the history, only shown)
vec2 v_UV;                        // the pixel's place: from gl_FragCoord (main), the same value in every program that draws a part of a frame
uniform int u_Debug = 0;
uniform int u_LightingFreeze = 0;   // 338: a short light change (a muzzle flash, reported by the engine: at most 6 frames): not written into the history, only shown
uniform int u_ParticleFreeze = 0;   // 349: this frame has a particle reactive mask and the shown colour is written into a separate target (DisplayOut)
uniform float u_AccCapSky = 15.5;   // beside and in the sky: the clouds drift, with the longer one they lagged (0.56 levels from SSAA, 0.42 with this)
uniform float u_AccCap = 15.5;   // the accumulation limit while still (from the jitter's phase count; an RGBA32F history)

uniform sampler2D u_Current;    // the jittered frame at the internal resolution (LDR)
uniform sampler2D u_History;    // the history at the output resolution
uniform int u_HistoryCarry = 0;  // 386: the history was scaled from the previous size (the state channel is mixed): it counts as young
uniform sampler2D u_Depth;      // depth at the internal resolution
uniform sampler2D u_Velocity;   // object velocities (xy uv; x > 5000: none)
uniform int u_HasVelocity = 0;
uniform sampler2D u_MotionTiles;   // MotionTiles.cqsh (4x4 internal pixels and three around them): r an object velocity or a mark there
uniform int u_HasMotionTiles = 0;
uniform int u_HasMotionFlag = 0;   // u_InternalMask's b is set (an opaque object moving this frame)
uniform int u_HistoryValid = 0;
uniform int u_CameraStill = 0;
uniform int u_LiveBackground = 0;   // 1: the AR camera picture is behind the scene
uniform int u_SettleReset = 0;   // 341: the first frame the camera stops after a fast motion
uniform int u_MinifyHold = 0;    // 327 / 328: only the field of view widened this frame (releasing the aim): the history keeps its weight
uniform mat4 u_InvViewProj;     // jittered
uniform mat4 u_PrevViewProj;    // the previous frame's unjittered matrix
uniform vec2 u_InTexel;         // 1 / internal resolution
uniform vec2 u_OutTexel;        // 1 / output resolution
uniform vec2 u_JitterUV;        // this frame's jitter (uv)
uniform float u_Feedback = 0.92;
uniform vec3 u_CameraPos;      // the camera's position in this and the previous frame (world)
uniform vec3 u_PrevCameraPos;
uniform int u_HasReactive = 0;    // u_InternalMask's g is set (the particle / transparent moving object mask)
uniform sampler2D u_PrevDepth;  // the previous frame's depth (internal resolution, jittered)
uniform int u_HasPrevDepth = 0;
uniform mat4 u_PrevInvViewProj; // the previous frame's unjittered inverse view-projection
uniform mat4 u_ViewProjNow;     // this frame's unjittered view-projection
uniform float u_ProjScale = 1.0; // this frame's focal length / the previous frame's (> 1 when the field of view narrows)
uniform int u_ShadowBoxCount = 0;
uniform sampler2D u_FogDelta;     // 367: display-space change of this frame's internal samples from the previous camera's distance fog
uniform int u_HasFogDelta = 0;    // (Composite.cqsh; written while the camera moves)
// OWN-1: compiled several times. TAAU.cqsh: everything; TAAUStill.cqsh / TAAUMove.cqsh: a frame without any of the events below (the debug
// view, a light change, particles / water in the reactive mask, a resized history, the first frame of a stop, a widening field of view) with the
// camera still / moving, the events and the stillness folded in at compile time (the uniforms stay
// declared for the C++ side). On GCN the full program used 128 registers (2 waves per SIMD) and 36 KB of code; the still one uses 84 (3 waves)
// and 12 KB, the moving one 27 KB (the GPU's 32 KB instruction cache)
#ifdef CQ_TAAU_QUIET
#define u_Debug 0
#define u_LightingFreeze 0
#ifdef CQ_TAAU_REACTIVE   // TAAUReactive.cqsh
#define u_ParticleFreeze 1
#define u_HasReactive 1
#else
#define u_ParticleFreeze 0
#define u_HasReactive 0
#endif
#define u_HistoryCarry 0
#define u_SettleReset 0
#define u_MinifyHold 0
#if CQ_TAAU_CAMERA_STILL   // while moving the distance fog's difference comes with nearly every frame: it stays in the moving program
#define u_HasFogDelta 0
#endif
#define u_CameraStill CQ_TAAU_CAMERA_STILL
#endif
// Liste 1 item 14: TAAUStillPlain.cqsh: the camera still, and nothing that moves (an object, its shadow) within reach of the pixel (TAAUStillRegions.cqsh)
#ifdef CQ_TAAU_NO_OBJECT
#define u_HasVelocity 0
#define u_HasMotionFlag 0
#define u_HistoryValid 1
#endif
// 386 / 361: the internal-resolution masks (MovingShadowMask.cqsh, RGBA8): r the moving shadow volume, g the reactive mask, b an opaque
// object moving this frame, a the sun shadow (one texture for them: TAAU binds 16 textures, the most a fragment stage has on every target GPU)
uniform sampler2D u_InternalMask;
uniform int u_HasShadowFactor = 0;   // u_InternalMask's a is the sun shadow
// the previous frame's ShadowOut (the 3x3's sun shadow + 2 in a moving shadow volume, 0: none; output resolution)
uniform sampler2D u_ShadowHistory;
uniform int u_HasShadowHistory = 0;
// 334: exact depth (ExactDepth: this frame's opaque draws without jitter, at 3 times the output resolution). The nearest / farthest view
// distance of the samples per output pixel (1e30: sky); this and the previous frame
uniform int u_HasExact = 0;
uniform int u_HasExactPrev = 0;
uniform sampler2D u_ExactRange;
uniform sampler2D u_ExactPrevRange;
uniform sampler2D u_ExactFar;         // 334: the colour of a two-surface pixel's far surface that does not fall into the 3x3 (ExactFill.cqsh; a 1: present)
uniform sampler2D u_ExactHist;        // 352: the history's Lanczos-3 sample while moving (ExactFill.cqsh; a 1: a single-surface pixel tracked with the exact depth,
uniform int u_HasExactHist = 0;       // 2: the camera motion of the 3x3's nearest depth, 0: none)
uniform sampler2D u_ExactWide;    // the nearest / farthest of u_ExactRange over 5x5 output pixels (ExactDepthWide.cqsh)
uniform sampler2D u_ExactShare;   // the share of the samples falling on the nearest surface (ExactDepthRange.cqsh)
uniform sampler2D u_ExactPrevShare;   // 336: the previous frame's u_ExactShare
uniform mat4 u_InvViewProjNow;   // this frame's unjittered inverse view-projection
// The sun's shadow of moving objects while the camera stands (SunLit.cqsh, SunNow.cqsh): a pixel whose shadow changes is accumulated as if fully lit, and this frame's shadow is put on the
// result. The three textures only a moving camera needs hold those passes' pictures then: this frame's samples fully lit (a 1; 0: a sample they do not know), the shown colour / the fully
// lit one in this frame and in the last one (a above 1: use it, 0: no value)
uniform int u_HasSunNow = 0;
#ifdef CQ_TAAU_NO_OBJECT
#define u_HasSunNow 0
#elif defined(CQ_TAAU_QUIET)
#if !CQ_TAAU_CAMERA_STILL
#define u_HasSunNow 0
#endif
#endif
#define u_SunLit u_ExactWide
#define u_SunNow u_FogDelta
#define u_SunBefore u_PrevDepth
bool g_Sun = false;
// (read again where they are needed: carried through the program they cost it a third of the pixels shaded at the same time)
vec3 SunNow() { return u_HasSunNow == 1 && g_Sun ? texelFetch(u_SunNow, ivec2(gl_FragCoord.xy), 0).rgb : vec3(1.0); }
vec3 SunBefore()
{
    if (u_HasSunNow == 0 || !g_Sun)
        return vec3(1.0);
    vec4 before = texelFetch(u_SunBefore, ivec2(gl_FragCoord.xy), 0);
    return before.a > 0.5 ? before.rgb : SunNow();
}
uniform vec2 u_ProjZ;            // this frame's projection's (2,2), (3,2) elements: distance = (3,2) / (z_ndc + (2,2))


// This frame's sample; in a pixel of a moving shadow without the shadow (what SunLit.cqsh does not know, a moving object's sample, so that the pixel's shadow leaves it as it is)
vec3 InputAt(ivec2 t)
{
    vec3 c = max(texelFetch(u_Current, t, 0).rgb, vec3(0.0));
    if (u_HasSunNow == 1 && g_Sun)
    {
        vec4 lit = texelFetch(u_SunLit, t, 0);
        c = lit.a > 0.5 ? lit.rgb : c / SunNow();
    }
    return c;
}

// The view distance from a depth value (depends on the projection's near / far plane; independent
// of the position)
float ViewW(vec2 uv, float depth)
{
    vec4 w = u_InvViewProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return 1.0 / max(abs(w.w), 1e-8);
}

// Disocclusion: the pixel's own point (its unjittered position uv, depth depth, its place in the previous frame prevUV, its distance
// prevW) was behind a clearly nearer surface in the previous frame (even the farthest of the previous depth's 2x2 footprint is near)
// and that surface moved at least one internal pixel away from this point this frame. The history is that occluder's colour (a blue
// trail on the wall opened from behind a cube). A subpixel wobble with head bob of an edge that stays the same, like a wall top and
// the sky, does not count as a disocclusion. The return value is the occluder's shift relative to this point (internal pixels; -1 if
// there is no occluder), occW the occluder's distance
float RevealShift(vec2 uv, vec2 prevUV, float prevW, vec2 inSize, out float occW)
{
    occW = 1e9;
    if (u_HasPrevDepth == 0 || u_CameraStill == 1 || any(lessThan(prevUV, vec2(0.0))) || any(greaterThan(prevUV, vec2(1.0))))
        return -1.0;
    ivec2 psz = textureSize(u_PrevDepth, 0);
    vec2 pp = prevUV * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float dmax = 0.0;
    for (int j = 0; j <= 1 * cqLoopOne; ++j)
    for (int i = 0; i <= 1 * cqLoopOne; ++i)
        dmax = max(dmax, CQ_SCENE_DEPTH(texelFetch(u_PrevDepth, clamp(p0 + ivec2(i, j), ivec2(0), psz - 1), 0).r));
    occW = ViewW(prevUV, dmax);
    if (dmax >= 1.0 || occW >= prevW * 0.85 - 0.05)
        return -1.0;
    // Where the occluder's point (its place in the previous frame) is this frame (assuming a static
    // surface)
    float dq = CQ_SCENE_DEPTH(texelFetch(u_PrevDepth, clamp(ivec2(prevUV * vec2(psz)), ivec2(0), psz - 1), 0).r);
    vec4 q = u_PrevInvViewProj * vec4(prevUV * 2.0 - 1.0, dq * 2.0 - 1.0, 1.0);
    q /= q.w;
    vec4 qn = u_ViewProjNow * q;
    if (qn.w <= 0.0)
        return 1e3;
    vec2 quv = qn.xy / qn.w * 0.5 + 0.5;
    return length((quv - uv) * inSize);
}

vec3 RGBToYCoCg(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 YCoCgToRGB(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

// 379: Lanczos-3 history sampling (6x6 taps, as in native TAA): a moving object's history is resampled with a subpixel shift every frame;
// Catmull-Rom weakened a thin line (the post of the target board) by ~12 % per frame, and as it accumulated the post stayed paler than with
// SSAA. Ringing prevention: the result is limited to the range of the 4x4 inner footprint. Only on a really sliding object (objectNear):
// static physics cubes write near-zero velocities too, and on them Lanczos increased the cubes' flicker while the camera was still
float Lanczos3(float x)
{
    x = abs(x);
    if (x < 1e-4)
        return 1.0;
    if (x >= 3.0)
        return 0.0;
    float px = 3.14159265 * x;
    return 3.0 * sin(px) * sin(px / 3.0) / (px * px);
}

vec3 SampleHistoryLanczos(vec2 uv)
{
    ivec2 hsz = textureSize(u_History, 0);
    vec2 pos = uv * vec2(hsz) - 0.5;
    vec2 base = floor(pos);
    vec2 f = pos - base;
    float wx[6], wy[6];
    for (int i = 0; i < 6 * cqLoopOne; ++i)
    {
        wx[i] = Lanczos3(float(i - 2) - f.x);
        wy[i] = Lanczos3(float(i - 2) - f.y);
    }
    vec3 sum = vec3(0.0);
    float wsum = 0.0;
    vec3 lo = vec3(1e9), hi = vec3(-1e9);
    ivec2 b = ivec2(base);
    for (int j = 0; j < 6 * cqLoopOne; ++j)
    for (int i = 0; i < 6 * cqLoopOne; ++i)
    {
        vec3 t = max(texelFetch(u_History, clamp(b + ivec2(i - 2, j - 2), ivec2(0), hsz - 1), 0).rgb, vec3(0.0));
        float w = wx[i] * wy[j];
        sum += t * w;
        wsum += w;
        if (i >= 1 && i <= 4 && j >= 1 && j <= 4)
        {
            lo = min(lo, t);
            hi = max(hi, t);
        }
    }
    return clamp(max(sum / max(wsum, 1e-4), vec3(0.0)), lo, hi);
}

// Catmull-Rom (16 texels with 9 bilinear taps), the result limited to the 2x2 texel range for ringing prevention
// Catmull-Rom (5 bilinear reads) history sampling. 352: while moving the history of most pixels is sampled with Lanczos-3 in
// ExactFill (u_ExactHist); this is only for the pixels it does not cover (object velocity, the history taken with its own motion)
vec3 SampleHistory(vec2 uv)
{
    vec2 size = 1.0 / u_OutTexel;
    vec2 pos = uv * size;
    vec2 c = floor(pos - 0.5) + 0.5;
    vec2 f = pos - c;
    // While the camera is still the history is at the exact texel position: copied as is
    if (all(lessThan(abs(f - round(f)), vec2(1e-3))))
        return max(texelFetch(u_History, clamp(ivec2(floor(pos - 0.5 + round(f))), ivec2(0), ivec2(size) - 1), 0).rgb, vec3(0.0));
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (c - 1.0) * u_OutTexel;
    vec2 t3 = (c + 2.0) * u_OutTexel;
    vec2 t12 = (c + w2 / w12) * u_OutTexel;
    vec3 r = texture(u_History, vec2(t12.x, t0.y)).rgb * (w12.x * w0.y)
           + texture(u_History, vec2(t0.x, t12.y)).rgb * (w0.x * w12.y)
           + texture(u_History, vec2(t12.x, t12.y)).rgb * (w12.x * w12.y)
           + texture(u_History, vec2(t3.x, t12.y)).rgb * (w3.x * w12.y)
           + texture(u_History, vec2(t12.x, t3.y)).rgb * (w12.x * w3.y);
    float wsum = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    r /= max(wsum, 1e-4);
    vec3 a = texture(u_History, (c + vec2(0.0, 0.0)) * u_OutTexel).rgb;
    vec3 b = texture(u_History, (c + vec2(1.0, 0.0)) * u_OutTexel).rgb;
    vec3 d = texture(u_History, (c + vec2(0.0, 1.0)) * u_OutTexel).rgb;
    vec3 e = texture(u_History, (c + vec2(1.0, 1.0)) * u_OutTexel).rgb;
    return clamp(r, min(min(a, b), min(d, e)), max(max(a, b), max(d, e)));
}

// 334: the colour of a surface that coincides with no internal sample this frame. If at the surface's place in the previous frame
// (on the pixel's centre ray, at the given distance; sky: the direction) there is an output pixel where the previous frame's exact
// depth shows only this surface, its history (the history of a mixed pixel carries the colour of another surface too, it is not
// taken)
bool SurfaceHistory(float dist, bool sky, out vec3 color)
{
    color = vec3(0.0);
    float zNdc = sky ? 0.999999 : u_ProjZ.y / dist - u_ProjZ.x;
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    if (pc.w <= 0.0)
        return false;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0))))
        return false;
    ivec2 psz = textureSize(u_ExactPrevRange, 0);
    vec2 pp = puv * vec2(psz) - 0.5;
    ivec2 p0 = ivec2(floor(pp));
    float best = 1e9;
    bool found = false;
    for (int k = 0; k < 4 * cqLoopOne; ++k)
    {
        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
        bool single = rr.x > 1e29 || rr.y <= rr.x * 1.02 + 0.02;
        bool match = sky ? rr.x > 1e29 : (single && abs(rr.x - pc.w) < 0.03 * pc.w + 0.02);
        float dq = length(vec2(q) - pp);
        if (match && dq < best)
        {
            best = dq;
            color = max(texelFetch(u_History, q, 0).rgb, vec3(0.0));
            found = true;
        }
    }
    return found;
}

// Liste 1 item 13: this frame's colour at the output pixel interpolated from the 4x4 internal samples around it with Catmull-Rom (the internal
// frame magnified like a spatial upscaler, the same sharpness at every output pixel's position between the internal samples), limited to the
// range of the 2x2 nearest samples (no ringing at an edge)
vec3 CurrentCatmullRom(vec2 inPos, ivec2 inMax)
{
    vec2 b = floor(inPos);
    vec2 f = inPos - b;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    float wx[4] = float[4](w0.x, w1.x, w2.x, w3.x);
    float wy[4] = float[4](w0.y, w1.y, w2.y, w3.y);
    ivec2 ib = ivec2(b);
    vec3 sum = vec3(0.0);
    vec3 lo = vec3(1e9), hi = vec3(-1e9);
    for (int j = 0; j < 4 * cqLoopOne; ++j)
        for (int i = 0; i < 4 * cqLoopOne; ++i)
        {
            vec3 c = InputAt(clamp(ib + ivec2(i - 1, j - 1), ivec2(0), inMax));
            sum += c * (wx[i] * wy[j]);
            if (i >= 1 && i <= 2 && j >= 1 && j <= 2)
            {
                lo = min(lo, c);
                hi = max(hi, c);
            }
        }
    return clamp(sum, lo, hi);
}

// 361: is the exact depth's near surface thin: on both sides (horizontally or vertically), 2 output pixels away, there is a farther surface
// or the sky (a post, a wire, a thin bar). On the silhouette of a large object one side is the object itself
// Returns the distance of what is behind it there: the surface at p is thin if this is clearly farther
float ExactBehind(ivec2 p)
{
    ivec2 emax = textureSize(u_ExactRange, 0) - 1;
    float xl = texelFetch(u_ExactRange, clamp(p + ivec2(-2, 0), ivec2(0), emax), 0).r;
    float xr = texelFetch(u_ExactRange, clamp(p + ivec2(2, 0), ivec2(0), emax), 0).r;
    float yd = texelFetch(u_ExactRange, clamp(p + ivec2(0, -2), ivec2(0), emax), 0).r;
    float yu = texelFetch(u_ExactRange, clamp(p + ivec2(0, 2), ivec2(0), emax), 0).r;
    return max(min(xl, xr), min(yd, yu));
}

// Liste 1 item 11: the average of two display colours taken in linear light (gamma 2.0), as SSAA averages its samples
vec3 MixLight(vec3 a, vec3 b, float t)
{
    return sqrt(max(a * a + (b * b - a * a) * t, vec3(0.0)));
}

// Liste 1 items 2, 4, 11: a history confirmed from the same surface that slides fast (more than 2 internal pixels a frame: the near ground, the walls beside a walk) or grows. A little beyond
// this frame's 3x3 range is light that changed on the way (a reflection, the lamps' falloff) and the growing history's softness: clipped as ever. Far beyond it may be a line thinner
// than an internal pixel that no sample of this frame hit: clipped, it was gone and began anew in every third frame, and the ground's lines were pale and broken while walking.
// Such a line leaves the range and comes back within a few frames, which the flicker counter knows (+ 6 for every change, - 1 a frame): two changes in short order keep it. What has
// left the range once and stays outside is no line but old: another picture on a screen, a shadow that went. The sun, a lamp or the sky light changed (u_KeepLines 0): clipped too
uniform int u_KeepLines = 1;
// While the camera stands, every sample of the 3x3 counts with a weight worked out from the places of the pixel's samples in the whole jitter cycle (TemporalKernel.h), in squared light as SSAA
// averages its own. The table is in u_ExactHist's place: rows of three weights by the pixel's place in its internal pixel (u_StillCells x u_StillCells) and the jitter's phase. 0: no table
uniform int u_StillCells = 0;
uniform int u_StillPhase = 0;
// The history's alpha below its whole numbers: the rest of the accumulated weight's half steps. A standing frame counts 0.06 to 1: without the rest most of them would not count at all
const float kStateFraction = 0.48;
const float kSlideCap = 9.0;     // the samples a pixel on a sliding object's foot gathers: those of one jitter cycle (half a sample a frame)
// An edge with one surface beside it on each side: two pixels away there is only the nearer one, and only the farther one opposite. Not a line narrower than that (the gap between two cubes far
// away, a thin pole), which has the same surface on both sides
bool OneSurfaceEachSide(ivec2 p, vec2 range)
{
    ivec2 most = textureSize(u_ExactRange, 0) - 1;
    float middle = range.y > 1e29 ? 1e29 : 0.5 * (range.x + range.y);
    vec2 a = texelFetch(u_ExactRange, ivec2(max(p.x - 2, 0), p.y), 0).rg, b = texelFetch(u_ExactRange, ivec2(min(p.x + 2, most.x), p.y), 0).rg;
    vec2 c = texelFetch(u_ExactRange, ivec2(p.x, max(p.y - 2, 0)), 0).rg, d = texelFetch(u_ExactRange, ivec2(p.x, min(p.y + 2, most.y)), 0).rg;
    return (a.y < middle && b.x > middle) || (b.y < middle && a.x > middle) || (c.y < middle && d.x > middle) || (d.y < middle && c.x > middle);
}
// The nearest and the farthest surface of the 5x5 output pixels around: from ExactDepthWide.cqsh, or, where its texture's place holds the fully lit samples (u_SunLit), put together here
vec2 WideRange(ivec2 p)
{
    if (u_HasSunNow == 0)
        return texelFetch(u_ExactWide, p, 0).rg;
    vec2 wide = vec2(1e30, 0.0);
    ivec2 most = textureSize(u_ExactRange, 0) - 1;
    for (int k = 0; k < 25 * cqLoopOne; ++k)
    {
        vec2 r = texelFetch(u_ExactRange, clamp(p + ivec2(k % 5 - 2, k / 5 - 2), ivec2(0), most), 0).rg;
        wide = vec2(min(wide.x, r.x), max(wide.y, r.y));
    }
    return wide;
}
// What the samples of a standing frame (squared light, with the table's weights) lack or have too much of the nearer surface: its share in the exact depth against its share in the weights,
// times the difference of both surfaces' colours. Nothing where this frame's 3x3 shows only one of them or something the exact depth does not know (a billboard, a texture with holes), and
// nothing where the surfaces touch (a wall's foot on the floor: no step in the distance that tells them apart) or have a pattern of their own (a surface's mean is not the colour at its edge)
vec3 StillShares(vec2 range, vec2 inPos, ivec2 base, ivec2 cell, ivec2 inMax)
{
    vec2 wide = WideRange(ivec2(gl_FragCoord.xy));
    bool sky = range.y > 1e29;
    vec4 near = vec4(0.0), far = vec4(0.0);
    float nearWeight = 0.0, farWeight = 0.0, stepSize = sky ? range.x : range.y - range.x;
    float nearSquare = 0.0, farSquare = 0.0;
    for (int k = 0; k < 9 * cqLoopOne; ++k)
    {
        ivec2 o = ivec2(k % 3 - 1, k / 3 - 1), t = clamp(base + o, ivec2(0), inMax);
        float dep = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r), w = dep >= 1.0 ? 1e9 : ViewW((vec2(t) + 0.5) * u_InTexel, dep);
        if (w < wide.x * 0.97 - 0.02 || w > (wide.y > 1e29 ? 1e30 : wide.y * 1.03 + 0.02))
            return vec3(0.0);
        float nearOff = abs(w - range.x), farOff = sky ? (w > 1e8 ? 0.0 : 1e30) : abs(w - range.y);
        vec3 c = InputAt(t);
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        vec4 add = vec4(c * c, 1.0) * exp(-2.7 * dot(d, d));
        vec3 row = texelFetch(u_ExactHist, cell + ivec2(o.y, 0), 0).rgb;
        float counts = o.x < 0 ? row.x : o.x == 0 ? row.y : row.z;
        float light = dot(c, c), square = light * light * add.a;
        if (min(nearOff, farOff) > 0.25 * stepSize)
            return vec3(0.0);
        if (nearOff < farOff)
        {
            near += add;
            nearWeight += counts;
            nearSquare += square;
        }
        else
        {
            far += add;
            farWeight += counts;
            farSquare += square;
        }
    }
    if (near.a < 1e-3 || far.a < 1e-3)
        return vec3(0.0);
    nearSquare /= near.a;
    farSquare /= far.a;
    near /= near.a;
    far /= far.a;
    vec3 differ = near.rgb - far.rgb;
    float nearLight = near.r + near.g + near.b, farLight = far.r + far.g + far.b;
    // (the spread of a surface's samples around its mean)
    float pattern = sqrt(max(max(nearSquare - nearLight * nearLight, farSquare - farLight * farLight), 0.0)) / max(abs(nearLight - farLight), 1e-5);
    return differ * ((1.0 - smoothstep(0.15, 0.5, pattern)) * (texelFetch(u_ExactShare, ivec2(gl_FragCoord.xy), 0).r * (nearWeight + farWeight) - nearWeight));
}
const float kStillSame = 0.08;   // a sample this near to the history's colour at its place saw the same picture
vec3 ClampButLines(vec3 h, vec3 lo, vec3 hi, float flicker)
{
    vec3 inside = clamp(h, lo, hi);
    if (flicker < 7.5 || u_KeepLines == 0)
        return inside;
    return inside + (h - inside) * smoothstep(0.008, 0.03, abs(h.x - inside.x));
}

// A pixel's state without the record of a gap (PassRawColor below): 40 + n above the weight's 64ths, where the flicker counter ends at 33. Read as flicker it changed the sky beside a wall in one
// program and not in the other
float WithoutGap(float state)
{
    float low = mod(state, 64.0);
    return low > 36.0 ? state - low : state;
}
#if defined(CQ_TAAU_PLAIN) || (defined(CQ_TAAU_QUIET) && !defined(CQ_TAAU_NO_OBJECT))
// Liste 1 items 2, 4, 11: ExactHist.cqsh already has the pixel's colour, from the raw samples of the last frames (RawColor): the history gets it as it is, with an accumulated weight
// that marks it for the sharpener (kRawWeight, HistoryGrowth.glsl)
uniform int u_StillMoves = 0;   // the camera stands, the raw samples' colours of what moves (ExactHistMoves.cqsh) are in u_ExactFar
bool PassRawColor(ivec2 outPix)
{
    vec4 raw = u_CameraStill == 1 ? texelFetch(u_ExactFar, outPix, 0) : texelFetch(u_ExactHist, outPix, 0);
    if (raw.a < 7.9)
        return false;
    // What stands still beside a moving object gathers its samples itself, once it has a few
    // The ground in a moving shadow does so from the start: its history has no shadow in it (SunLit.cqsh)
    if (u_HasSunNow == 1 && raw.a < 20.0 && texelFetch(u_SunNow, outPix, 0).a > 1.5)
        return false;
    if (u_CameraStill == 1 && raw.a < 20.0 && mod(texelFetch(u_History, outPix, 0).a, 8192.0) > 128.0 * (kRawWeight - 0.75))
        return false;
    // (8192: a moving object, as below; 40 + n: a gap is known here for n more frames, ExactHist.cqsh)
    float gapFrames = raw.a > 20.0 || u_CameraStill == 1 ? 0.0 : floor((raw.a - 13.0) * 16.0 + 0.5);
    FragColor = vec4(raw.rgb, 128.0 * kRawWeight + (raw.a > 20.0 ? 8192.0 : gapFrames > 0.0 ? 40.0 + gapFrames : 0.0));
    DisplayOut = FragColor;
    ShadowOut = 0.0;
    if (u_ShadowBoxCount > 0 && u_HasShadowFactor == 1)
    {
        vec2 inSize = floor(1.0 / u_InTexel + 0.5);
        ivec2 base = ivec2(floor((v_UV + u_JitterUV) * inSize));
        float shadow = 0.0;
        for (int k = 0; k < 9; ++k)
            shadow += texelFetch(u_InternalMask, clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), ivec2(inSize) - 1), 0).a;
        ShadowOut = shadow / 9.0 + 2.0;
    }
    return true;
}
#endif

#ifdef CQ_TAAU_PLAIN
// Liste 1 item 14: the plain pixels of a frame in which the camera moves (ExactHist.cqsh marks them): the 3x3 internal samples all lie on the one surface
// (or in the sky) the exact depth shows, the previous frame's exact depth confirms the history's place, nothing moves here and the history is not young.
// This is what the whole program below comes to for such a pixel, step by step the same: whoever changes the one changes the other
// (test taau_plain_same_picture). Every pixel used to pay for the whole program, also in the sky: 3.4 ms at 1080p on an RX 580
void ResolveTAAU()
{
    v_UV = gl_FragCoord.xy * u_OutTexel;
    ivec2 outPix = ivec2(gl_FragCoord.xy);
    if (PassRawColor(outPix))
        return;
    vec4 exHist = texelFetch(u_ExactHist, outPix, 0);
    vec2 inSize = floor(1.0 / u_InTexel + 0.5);
    ivec2 inMax = ivec2(inSize) - 1;
    vec2 inPos = (v_UV + u_JitterUV) * inSize - 0.5;
    ivec2 base = ivec2(floor(inPos + 0.5));
    vec2 exactRange = texelFetch(u_ExactRange, outPix, 0).rg;
    float exactW = exactRange.x;
    bool exactSky = exactW > 1e29;
    // This frame's colour: on a surface the Blackman-Harris approximation, in the sky the wide Gauss
    vec3 sum = vec3(0.0), mn = vec3(1e9), mx = vec3(-1e9);
    float wsum = 0.0, wmax = 0.0, m1 = 0.0, closest = 1.0, bestDistance = 1e30;
    ivec2 closestTex = clamp(base, ivec2(0), inMax), fogTex = clamp(base - 1, ivec2(0), inMax);
    for (int k = 0; k < 9; ++k)
    {
        ivec2 t = clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax);
        vec3 c = max(texelFetch(u_Current, t, 0).rgb, vec3(0.0));
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        float w = exp((exactSky ? -0.62 : -2.7) * dot(d, d));
        sum += c * w;
        wsum += w;
        wmax = max(wmax, w);
        vec3 yc = RGBToYCoCg(c);
        mn = min(mn, yc);
        mx = max(mx, yc);
        m1 += yc.x;
        float dep = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r);
        if (dep < closest)
        {
            closest = dep;
            closestTex = t;
        }
        if (u_HasFogDelta == 1 && !exactSky)
        {
            float e = abs(ViewW((vec2(t) + 0.5) * u_InTexel, dep) - exactW);
            if (e < bestDistance)
            {
                bestDistance = e;
                fogTex = t;
            }
        }
    }
    vec3 current = sum / wsum;
    // The speed on the screen (the 3x3's nearest depth) and the history's place (the exact depth)
    vec2 closestUV = (vec2(closestTex) + 0.5) * u_InTexel;
    vec4 world = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closest * 2.0 - 1.0, 1.0);
    float curW = 1.0 / max(abs(world.w), 1e-8);
    world /= world.w;
    vec4 prevClip = u_PrevViewProj * world;
    vec2 velocity = prevClip.w <= 0.0 ? vec2(0.0) : (closestUV - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
    float speedPx = length(velocity * inSize);
    vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, exactSky ? 0.999999 : u_ProjZ.y * 0.5 * (1.0 / exactRange.x + 1.0 / exactRange.y) - u_ProjZ.x, 1.0);   // the depth in the pixel's middle (ExactHist.cqsh)
    wp /= wp.w;
    vec4 pc = u_PrevViewProj * wp;
    vec2 prevUV = pc.xy / pc.w * 0.5 + 0.5;
    vec3 history = max(exHist.rgb, vec3(0.0));
    if (u_HasFogDelta == 1)
        history = max(history + texelFetch(u_FogDelta, fogTex, 0).rgb, vec3(0.0));
    vec2 outSize = 1.0 / u_OutTexel;
    float stateBefore = WithoutGap(mod(max(texelFetch(u_History, clamp(ivec2(prevUV * outSize), ivec2(0), ivec2(outSize) - 1), 0).a, 0.0), 8192.0));
    float lowBefore = stateBefore - 64.0 * floor(stateBefore / 64.0 + 1e-3);
    float flickerBefore = floor(lowBefore * 0.5 + 1e-3);
    bool outsideBefore = lowBefore - 2.0 * flickerBefore > 0.5;
    vec3 historyY = RGBToYCoCg(history);
    bool outsideNow = any(lessThan(historyY, mn - vec3(0.01))) || any(greaterThan(historyY, mx + vec3(0.01)));
    float flicker = exactSky ? 0.0 : clamp(flickerBefore - 1.0 + ((outsideNow != outsideBefore) ? 6.0 : 0.0), 0.0, 16.0);
    float magnify = closest < 1.0 ? max(prevClip.w / curW * u_ProjScale - 1.0, 0.0) : 0.0;
    // The history confirmed from the same surface all around its place stays unclipped (352), a fast or growing one keeps its lines
    bool sameSurface = exHist.a > 5.1;
    bool slow = sameSurface && speedPx < 2.0;
    float magnifyNow = prevClip.w > 0.0 ? magnify : 0.0;
    if (!(slow && magnifyNow < 0.002))
    {
        vec3 lo = mn;
        if (slow && exHist.a > 5.2 && magnifyNow < 0.02)
            lo.x = min(lo.x, historyY.x);
        history = YCoCgToRGB(sameSurface ? ClampButLines(historyY, lo, mx, flicker) : clamp(historyY, lo, mx));
    }
    float feedback = u_Feedback + (0.85 - u_Feedback) * clamp(speedPx / 16.0, 0.0, 1.0);
    if (magnify > 0.0)
        feedback = min(feedback, HistoryKept(magnify, kGrowthTAAU));
    float alpha = max((1.0 - feedback) * (exactSky ? 1.0 : wmax), 0.02);
    vec3 accumulated = max(history + (current - history) * alpha, vec3(0.0));   // (not mix(), as in the whole program below: the same rounding)
    float lightOver = max(RGBToYCoCg(history).x, RGBToYCoCg(current).x) - m1 / 9.0;
    if (lightOver > 0.06)
        accumulated += (MixLight(history, current, alpha) - accumulated) * smoothstep(0.06, 0.15, lightOver);
    FragColor = vec4(accumulated, 512.0 + flicker * 2.0 + (outsideNow ? 1.0 : 0.0));
    DisplayOut = FragColor;
    ShadowOut = 0.0;
    if (u_ShadowBoxCount > 0 && u_HasShadowFactor == 1)
    {
        float shadow = 0.0;
        for (int k = 0; k < 9; ++k)
            shadow += texelFetch(u_InternalMask, clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax), 0).a;
        ShadowOut = shadow / 9.0 + 2.0;
    }
}
#else
void ResolveTAAU()
{
    v_UV = gl_FragCoord.xy * u_OutTexel;
#ifdef CQ_TAAU_QUIET
    // As a minimum with 1 the compiler still knows the longest run: it unrolls the loop but keeps its exits, the reads stay one after the other (the
    // moving program 3.85 -> 3.6 ms, the still one 2.05 -> 1.8 on an RX 580)
    cqLoopOne = min(textureSize(u_Depth, 0).x, 1);
#ifndef CQ_TAAU_NO_OBJECT
    if ((u_CameraStill == 1 ? u_StillMoves : u_HasExactHist) == 1 && PassRawColor(ivec2(gl_FragCoord.xy)))
        return;
#endif
#else
    // The full program has no registers left for that (4.4 against 7.3 ms)
    cqLoopOne = textureSize(u_Depth, 0).x > 0 ? 1 : 0;
#endif
    ShadowOut = 0.0;
    vec2 inSize = floor(1.0 / u_InTexel + 0.5);
    ivec2 inMax = ivec2(inSize) - 1;
    // The centre of the output pixel in this frame's jittered internal resolution coordinates (the texel
    // centres are integers)
    vec2 inPos = (v_UV + u_JitterUV) * inSize - 0.5;
    ivec2 base = ivec2(floor(inPos + 0.5));
    // (the table's 3x3 lies around the sample nearest to the middle of the pixel's cell)
    ivec2 stillCell = ivec2(0);
    if (u_CameraStill == 1 && u_StillCells > 0)
    {
        // (precise, and the 1 / 1024 of TemporalKernel.cpp: every program made from this file has to take the same cell and the same sample, also where a sample lies just between two pixels)
        precise vec2 place = gl_FragCoord.xy * inSize * u_OutTexel + 0.5 / float(u_StillCells);
        vec2 whole = floor(place);
        stillCell = clamp(ivec2((place - whole) * float(u_StillCells)), ivec2(0), ivec2(u_StillCells - 1));
        base = ivec2(whole + floor(vec2(stillCell) / float(u_StillCells) + u_JitterUV * inSize + 1.0 / 1024.0));
        stillCell = ivec2(stillCell.x * 3 + 1, stillCell.y + u_StillPhase * u_StillCells);
    }
    // Where a slowly sliding object touches the ground: the pixel goes along with it (ExactHistMoves.cqsh, RawSlide), gathers its samples like a still one and is not clipped to this frame's
    bool slides = false;
#if defined(CQ_TAAU_QUIET) && !defined(CQ_TAAU_NO_OBJECT)
    if (u_CameraStill == 1 && u_StillMoves == 1)
    {
        float mark = texelFetch(u_ExactFar, ivec2(gl_FragCoord.xy), 0).a;
        slides = mark > 2.5 && mark < 3.5;
    }
#endif
    vec3 sum = vec3(0.0);
    float wsum = 0.0;
    float wmax = 0.0;
    vec3 sumS = vec3(0.0);      // 366: a wide Gauss (sigma 0.9 in output pixels): independent of the output column's position relative to the internal samples
    float wsumS = 0.0;
    vec3 sumSky = vec3(0.0);    // 336: the same wide Gauss, sky samples only
    float wsumSky = 0.0;
    bool inBoxSurface = false;  // an internal sample falling in the pixel's own area hit a surface (a thin post the exact depth missed)
    vec3 sumN = vec3(0.0);      // the still camera's samples in squared light
    float wsumN = 0.0;
    float wz[9];                // the 3x3's view distances (sky 1e9): the thin gap pattern
    float wNearest = 1e9, wFarthest = 0.0;   // the 3x3's nearest / farthest view distance (without the sky)
    bool skyNear = false;       // sky in the 3x3: a silhouette edge (wall top / sky)
    vec3 mn = vec3(1e9), mx = vec3(-1e9), m1 = vec3(0.0), m2 = vec3(0.0);
    float closest = 1.0;
    ivec2 closestTex = clamp(base, ivec2(0), inMax);
    float farthest = 0.0;       // the 3x3's farthest (non-sky) depth: for the edge parallax
    ivec2 farTex = closestTex;
    bool moving = false;
    float movDepth = 1.0;       // the nearest of the motion-flagged (moving object) samples in the 3x3 (309: the contact edge)
    ivec2 movTex = closestTex;
    // The pixel's own point: the internal sample nearest to the output pixel. The samples of the same surface (their distance
    // close to this point's) are gathered in a separate range: the history of a disoccluded pixel is clipped only to the
    // colours of its own surface
    ivec2 cTex = clamp(base, ivec2(0), inMax);
    float cDepth = CQ_SCENE_DEPTH(texelFetch(u_Depth, cTex, 0).r);
    // No object velocity and no mark of the motion vector pass around this pixel (MotionTiles.cqsh, the usual case): the velocity buffer is not read
    bool velocityNear = u_HasVelocity == 1 && (u_HasMotionTiles == 0 || texelFetch(u_MotionTiles, cTex / 4, 0).r > 0.5);
    vec2 cUV = (vec2(cTex) + 0.5) * u_InTexel;
    float cW = ViewW(cUV, cDepth);
    // 334: the output pixel's exact depth: the nearest / farthest surface of its samples (1e30:
    // sky)
    ivec2 outPix = ivec2(gl_FragCoord.xy);
    bool exactActive = u_HasExact == 1 && u_CameraStill == 0;
    // 361: the exact depth is also read while the camera is still (thin surface tests below)
    vec2 erAll = u_HasExact == 1 ? texelFetch(u_ExactRange, outPix, 0).rg : vec2(1e30);
    vec2 exactRange = exactActive ? erAll : vec2(0.0);
    if (u_HasSunNow == 1)
        g_Sun = texelFetch(u_SunNow, outPix, 0).a > 1.5;
    bool exactSky = exactRange.x > 1e29;
    bool exactSingle = exactActive && (exactSky || exactRange.y <= exactRange.x * 1.02 + 0.02);
    float exactW = exactRange.x;
    // Surface groups: the pixel's near (N) and far (F) surface in the exact depth; the weighted colour and colour range (YCoCg) of
    // this frame's 3x3 internal samples falling into each group, gathered in the loop below
    float dN = exactRange.x, dF = exactRange.y;
    bool fSky = dF > 1e29;
    vec3 cN = vec3(0.0), cF = vec3(0.0);
    float wN = 0.0, wF = 0.0, wNmax = 0.0, wFmax = 0.0;
    vec3 bNlo = vec3(1e9), bNhi = vec3(-1e9), bFlo = vec3(1e9), bFhi = vec3(-1e9);
    // 334: does the exact depth show the same surfaces as the scene in this pixel: the distance of every 3x3 internal sample must be within
    // the range of the surfaces around the exact depth (5x5 output pixels). If there is an unrecorded draw (a billboard, an alpha-tested
    // instance) the exact depth is not used (the pixel's colour as before)
    bool exactOk = exactActive;
    vec2 exactWide = exactActive ? WideRange(outPix) : vec2(0.0);
    vec3 stillRow = vec3(0.0);
    for (int y = -1; y <= 1 * cqLoopOne; ++y)
    for (int x = -1; x <= 1 * cqLoopOne; ++x)
    {
        if (x == -1 && u_CameraStill == 1 && u_StillCells > 0)
            stillRow = texelFetch(u_ExactHist, stillCell + ivec2(y, 0), 0).rgb;
        ivec2 t = clamp(base + ivec2(x, y), ivec2(0), inMax);
        vec3 c = InputAt(t);
        // The distance in output pixels (internal pixels / scale): the filter stays narrow in the output pixel, the detail
        // accumulates over the jitter cycle
        vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
        // While moving a Blackman-Harris approximation (the edges stay soft every frame); while still a narrow filter: a wide
        // filter spread every sample onto the neighbouring output pixels and blurred the accumulated upscaling
        float w = exp(-2.7 * dot(d, d));
#ifndef CQ_TAAU_NO_OBJECT   // (it asks for them below, where it needs one)
        sum += c * w;
        wsum += w;
        wmax = max(wmax, w);
        float ws = exp(-0.62 * dot(d, d));
        sumS += c * ws;
        wsumS += ws;
        if (CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r) >= 1.0)
        {
            sumSky += c * ws;
            wsumSky += ws;
        }
        else if (max(abs(d.x), abs(d.y)) < 0.5)
            inBoxSurface = true;
#endif
        float wn = u_StillCells == 0 || slides ? w : x < 0 ? stillRow.x : x == 0 ? stillRow.y : stillRow.z;
        sumN += c * c * wn;
        wsumN += wn;
        vec3 yc = RGBToYCoCg(c);
        mn = min(mn, yc);
        mx = max(mx, yc);
        m1 += yc;
        m2 += yc * yc;
        float dep = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r);
        float wd = dep >= 1.0 ? 1e9 : ViewW((vec2(t) + 0.5) * u_InTexel, dep);
        wz[(y + 1) * 3 + (x + 1)] = wd;
        if (wd < 1e8)
        {
            wNearest = min(wNearest, wd);
            wFarthest = max(wFarthest, wd);
        }
        if (exactActive)
        {
            exactOk = exactOk && (wd > 1e8 ? exactWide.y > 1e29 : (wd >= exactWide.x * 0.97 - 0.02 && (exactWide.y > 1e29 || wd <= exactWide.y * 1.03 + 0.02)));
            // 352: if a sample is within the tolerance of both surfaces (the two-surface threshold 2 %, the tolerance 3 %: the gaps between
            // the pyramid's cubes) it goes to the nearer one. The near surface used to be checked first, so the gap's samples counted toward
            // the front face, the far group stayed empty, the setup failed in that frame and the gaps flickered while going back and forth
            bool nearOk = exactSky ? wd > 1e8 : (wd < 1e8 && abs(wd - dN) < 0.03 * dN + 0.02);
            bool farOk = !exactSingle && (fSky ? wd > 1e8 : (wd < 1e8 && abs(wd - dF) < 0.03 * dF + 0.02));
            bool inN = nearOk && !(farOk && abs(wd - dF) < abs(wd - dN));
            bool inF = farOk && !inN;
            if (inN)
            {
                cN += c * w; wN += w; wNmax = max(wNmax, w);
                bNlo = min(bNlo, yc); bNhi = max(bNhi, yc);
            }
            if (inF)
            {
                cF += c * w; wF += w; wFmax = max(wFmax, w);
                bFlo = min(bFlo, yc); bFhi = max(bFhi, yc);
            }
        }
        if (dep >= 1.0)
            skyNear = true;
        if (dep < closest)
        {
            closest = dep;
            closestTex = t;
        }
        if (dep < 1.0 && dep > farthest)
        {
            farthest = dep;
            farTex = t;
        }
        if (u_HasMotionFlag == 1 && texelFetch(u_InternalMask, t, 0).b > 0.5)
        {
            moving = true;
            if (dep < movDepth)
            {
                movDepth = dep;
                movTex = t;
            }
        }
    }
    vec3 current = sum / max(wsum, 1e-4);
    // The near surface's share among the samples (ExactDepthRange.cqsh)
    bool exactMixed = exactOk && !exactSingle;
    float fNear = exactMixed ? texelFetch(u_ExactShare, outPix, 0).r : 1.0;
    // The pixel's colour this frame from the surface groups, with their shares in the exact depth (the edge softens with the exact depth's
    // coverage). The colour of a surface not sampled this frame (a strip the size of an internal pixel is missed in some frames of the
    // jitter) from its own history at its previous place. This frame's 3x3 used to carry only the colour of the surrounding surfaces, and
    // when the history was clipped to it the sky strip under the bridge disappeared or looked broken. The history's clip range is the
    // groups' colour range too (another surface's colour does not get in)
    bool exactRecon = false;
    bool exactFromHistory = false;
    vec3 exLo = vec3(0.0), exHi = vec3(0.0);
    vec3 exCN = vec3(0.0), exCF = vec3(0.0);   // the surfaces' colours this frame (clamping the history's coverage)
    if (exactOk)
    {
        vec3 CN = vec3(0.0), CF = vec3(0.0);
        bool okN = wN > 0.0, okF = !exactMixed || wF > 0.0;
        bool histN = false, histF = false;
        if (okN)
            CN = cN / wN;
        else if (u_HasExactPrev == 1)
        {
            okN = SurfaceHistory(dN, exactSky, CN);
            histN = okN;
        }
        if (exactMixed)
        {
            if (wF > 0.0)
                CF = cF / wF;
            else if (u_CameraStill == 1)
                okF = false;   // (no ExactFill pass)
            else
            {
                vec4 ef = texelFetch(u_ExactFar, outPix, 0);
                okF = ef.a > 0.5;
                CF = ef.rgb;
                histF = okF;
            }
        }
        if (okN && okF)
        {
            exactRecon = true;
            exactFromHistory = histN || histF;
            exCN = CN;
            exCF = CF;
            current = exactMixed ? mix(CF, CN, fNear) : CN;
            const vec3 padH = vec3(0.02, 0.01, 0.01);
            vec3 yN = RGBToYCoCg(CN), yF = RGBToYCoCg(CF);
            exLo = histN ? yN - padH : bNlo;
            exHi = histN ? yN + padH : bNhi;
            if (exactMixed)
            {
                exLo = min(exLo, histF ? yF - padH : bFlo);
                exHi = max(exHi, histF ? yF + padH : bFhi);
            }
            float wE = max(wNmax, wFmax);
            wmax = wE > 0.0 ? wE : 1.0;
        }
    }
    // Depth silhouette: sky in the 3x3 or a distance difference over 2 %. The thin gap pattern: in a row / column the middle sample
    // is deeper than the two beside it, and the two sides are at the same distance (the gap between cubes); does not count as a
    // silhouette
    bool silhouette = skyNear || (wFarthest - wNearest > 0.02 * wNearest + 0.02);
    // 361: is the exact depth's near surface a thin one (a farther surface or the sky shows behind it in the 3x3 and 2 pixels away on both
    // sides: a post, a wire, a thin bar) and, if so, does any sample of the 3x3 represent it (on a single surface the tolerance follows the
    // surface's own depth slope, at most the old 3 %; on a mixed pixel it is narrow). The textures are read only on silhouette pixels and
    // the sample loop runs only for thin surfaces
    // Liste 1 item 1: in the last rows above the foot of a post the ground right behind it is within these 3 %. footMissed: thin by a narrow tolerance
    // and none of the 3x3's samples reached it; only used where a moving object was (vacated below), on a still slope the ground itself would count
    bool thinWide = skyNear || wFarthest > erAll.x * 1.03 + 0.02;
    bool footMissed = u_CameraStill == 0 && wNearest >= erAll.x * 1.004 + 0.02;
    float behind = erAll.x < 1e29 && (thinWide || footMissed) ? ExactBehind(outPix) : 0.0;
    bool exThin = thinWide && behind > erAll.x * 1.03 + 0.02;
    // While the camera stands also a gap between two near surfaces (the cubes of a pyramid far away): the exact depth shows two surfaces in the pixel and this frame's 3x3 has no sample of one of
    // them. Its range is that of the other surface alone and must not limit the history (thinHold): the gap kept its colour only in the rows whose flicker counter was full, a dotted line
    exThin = exThin || (u_CameraStill == 1 && u_HasExact == 1 && erAll.x < 1e29 && erAll.y > erAll.x * 1.02 + 0.02 &&
                        (erAll.y > 1e29 ? !skyNear : (wFarthest * 2.0 < erAll.x + erAll.y || wNearest * 2.0 > erAll.x + erAll.y)));
    footMissed = footMissed && behind > erAll.x * 1.004 + 0.02;
    bool nearRep = false;
    if (exThin)
    {
        float tolR = erAll.y <= erAll.x * 1.02 + 0.02 ? min(0.03 * erAll.x + 0.02, (erAll.y - erAll.x) * 3.75 + 0.003 * erAll.x + 0.01)
                                                      : 0.004 * erAll.x + 0.02;
        for (int k = 0; k < 9 * cqLoopOne; ++k)
            nearRep = nearRep || (wz[k] < 1e8 && abs(wz[k] - erAll.x) < tolR);
    }
    // 309: the contact edge of a moving object (the bottom edge of a cube dragged on the ground): the 3x3's nearest sample is the
    // static ground in front of it, the cube only a few centimetres behind it. The edge slides with the cube: if the object with an
    // exact velocity is behind the nearest static sample by the contact margin (it is not passing behind a static object) the edge's
    // history is taken with the object's motion (the same as native TAA)
    bool closestMoved = false;   // 352: 309 changed the nearest sample (ExactFill's history sample was not taken with this reprojection)
    if (velocityNear && movDepth < 1.0 && closest < movDepth)
    {
        vec4 sv = texelFetch(u_Velocity, closestTex, 0);
        vec4 mv = texelFetch(u_Velocity, movTex, 0);
        float wS = ViewW((vec2(closestTex) + 0.5) * u_InTexel, closest);
        if (sv.x >= 5000.0 && mv.x < 5000.0 && mv.z > 0.75 && ViewW((vec2(movTex) + 0.5) * u_InTexel, movDepth) - wS < 0.03 * wS + 0.05)
        {
            closest = movDepth;
            closestTex = movTex;
            closestMoved = true;
        }
    }
    // Reprojection: the 3x3's nearest depth (at an edge, the motion of the front face)
    vec2 closestUV = (vec2(closestTex) + 0.5) * u_InTexel;
    vec4 world = u_InvViewProj * vec4(closestUV * 2.0 - 1.0, closest * 2.0 - 1.0, 1.0);
    float curW = 1.0 / max(abs(world.w), 1e-8);   // view distance
    world /= world.w;
    vec4 prevClip = u_PrevViewProj * world;
    // The view direction rotation (radians / frame): when the camera turns around an object the faces turn, the paths that trust the
    // history close (the same as TAA)
    float viewTurn = (closest < 1.0 && u_CameraStill == 0) ? length(cross(normalize(world.xyz - u_CameraPos), normalize(world.xyz - u_PrevCameraPos))) : 0.0;
    vec2 velocity = (closestUV - u_JitterUV) - (prevClip.xy / prevClip.w * 0.5 + 0.5);
    if (u_CameraStill == 1 || prevClip.w <= 0.0)
        velocity = vec2(0.0);
    bool objectVelocity = false;
    bool exactObject = false;   // the history is tracked with the moving object's exact velocity (the object itself or its edge)
    if (velocityNear)
    {
        vec4 ov = texelFetch(u_Velocity, closestTex, 0);
        if (ov.x < 5000.0)
        {
            velocity = ov.xy;
            objectVelocity = true;
            exactObject = ov.z > 0.75;
        }
    }
    // 309: only motion whose velocity is not known exactly (an approximately fast graph material, the edge of an object passing behind a
    // static object) is drawn with little history. The history weight of every pixel with a moving object in its 3x3 used to drop to 50 %:
    // the dragged cube tracked with an exact velocity was half made of a single jittered sample every frame, and its edges looked
    // stair-stepped (in native TAA an object with an exact velocity goes the normal way anyway)
    // 361: the exact depth shows a thin near surface in this output pixel that no sample of the 3x3 represents: an object thinner than an
    // internal pixel (the post of a distant target) fell between the samples in this jitter phase. The pixel is not treated as vacated (the
    // w = 2 mark of a sliding target's old place used to throw its history away) and its history is not clamped while the camera is still
    // (below). With TAA + NIS the posts under the bridge flickered while standing and while jumping (steady with SSAA)
    bool missedNear = exThin && !nearRep;
    // 397: an object moving slower than 0.1 internal pixels per frame with an exact velocity (the pyramid's cubes settling for a second
    // after a bullet's push: ~1 mm, under 0.06 pixels per frame): its history is reprojected with the object's own exact velocity, so the
    // pixel is treated like a still surface (as native TAA does for slow exact objects). It went the moving-object way: no still
    // accumulation, no particle / light freeze and no flicker hold, and the gaps between the cubes faded to half for half a second after
    // every shot (with the muzzle smoke over them). The nearest motion-flagged sample of the 3x3 must be that slow too
    bool microObject = false;
    // Only while the camera is still: a camera-attached object (the pistol and the arms) hardly moves on the screen while the camera
    // still moves (walking, then stopping for ~1 s): treated like a still surface its history was taken as the ground's behind it, and
    // for about a second after stopping the weapon and hands looked eaten into dots (TAA + NIS, TAA + CAS; native TAA and SSAA were
    // clean). Pistol and arms vs SSAA after walking and stopping: 2.65 levels off (the worst frame 4.68) -> 1.90 (2.60)
    if (objectVelocity && exactObject && u_CameraStill == 1 && length(velocity * inSize) < 0.1)
    {
        microObject = true;
        if (moving && movTex != closestTex)
        {
            vec4 mv = texelFetch(u_Velocity, movTex, 0);
            microObject = mv.x < 5000.0 && mv.z > 0.75 && length(mv.xy * inSize) < 0.1;
        }
    }
    if (slides)
    {
        velocity = texelFetch(u_ExactFar, ivec2(gl_FragCoord.xy), 0).xy;
        exactObject = true;
        microObject = true;
    }
    if (microObject)
    {
        moving = false;
        objectVelocity = false;
    }
    bool movingStrict = moving && !exactObject;
    // 334: an object really sliding in the pixel (the nearest sample's velocity on screen above 0.02 internal pixels; static physics cubes
    // write near-zero velocities too, and counting them turned off the flicker hold in the pyramid's gaps and made them blink while the
    // camera was still)
    bool objectNear = objectVelocity && length(velocity * inSize) > 0.02;
    // Is the pixel's own surface the 3x3's nearest surface (the sky never is) and is it a thin gap surrounded by the nearest surface
    // on both sides (between the cubes: the gap slides with the front faces)
    bool onClosestSurface = cDepth < 1.0 && abs(cW - curW) < 0.03 * curW + 0.02;
    bool enclosedGap = false;
    if (closest < 1.0 && !onClosestSurface)
    {
        bool nr[8];
        const ivec2 axisOff[8] = ivec2[](ivec2(-1, 0), ivec2(1, 0), ivec2(0, 1), ivec2(0, -1), ivec2(2, 0), ivec2(-2, 0), ivec2(0, -2), ivec2(0, 2));
        for (int k = 0; k < 8 * cqLoopOne; ++k)
        {
            ivec2 t = clamp(cTex + axisOff[k], ivec2(0), inMax);
            float ad = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r);
            nr[k] = ad < 1.0 && abs(ViewW((vec2(t) + 0.5) * u_InTexel, ad) - curW) < 0.02 * curW + 0.02;
        }
        // nr: 0 left1, 1 right1, 2 up1, 3 down1, 4 right2, 5 left2, 6 down2, 7 up2
        enclosedGap = ((nr[0] || nr[5]) && (nr[1] || nr[4])) || ((nr[2] || nr[7]) && (nr[3] || nr[6]));
    }
    vec2 prevUV = v_UV - velocity;
    bool ownMoved = false;
    if (u_HistoryValid == 0 || any(lessThan(prevUV, vec2(0.0))) || any(greaterThan(prevUV, vec2(1.0))))
    {
        FragColor = vec4(current, 0.0);
        DisplayOut = FragColor;
        if (u_Debug == 1)
            DebugOut = vec4(1.0);   // white: no history / from off screen
        return;
    }
    // 334: in a pixel where the exact depth shows a single surface (and matches the scene) the history is taken with that surface's own
    // motion (not that of the 3x3's nearest surface: in the sky strip under the bridge the nearest surface is the bridge, and the history
    // came from the bridge's old place) and validated with the previous frame's exact depth: if the surface was visible at that place in
    // the previous frame too the history is valid, otherwise it is a disocclusion. The strip counted as an "opened area" every frame, its
    // history was dropped, and it disappeared or looked broken while jumping
    bool exactTrack = false, exactValid = false;
    if (exactOk && exactSingle && u_HasExactPrev == 1 && !objectVelocity && !moving)
    {
        float zNdc = exactSky ? 0.999999 : u_ProjZ.y * 0.5 * (1.0 / exactRange.x + 1.0 / exactRange.y) - u_ProjZ.x;   // in the pixel's middle (ExactHist.cqsh)
        vec4 wp = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zNdc, 1.0);
        wp /= wp.w;
        vec4 pc = u_PrevViewProj * wp;
        if (pc.w > 0.0)
        {
            vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
            if (all(greaterThanEqual(puv, vec2(0.0))) && all(lessThanEqual(puv, vec2(1.0))))
            {
                exactTrack = true;
                ivec2 psz = textureSize(u_ExactPrevRange, 0);
                vec2 pp = puv * vec2(psz) - 0.5;
                ivec2 p0 = ivec2(floor(pp));
                vec2 pf = pp - vec2(p0);
                float surfaceShare = 0.0;   // sky pixel: the surface share in the previous frame within the history's bilinear footprint
                for (int k = 0; k < 4 * cqLoopOne; ++k)
                {
                    ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
                    vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
                    exactValid = exactValid || (exactSky ? rr.y > 1e29
                                                         : (pc.w >= rr.x * 0.97 - 0.02 && pc.w <= (rr.y > 1e29 ? 1e30 : rr.y * 1.03 + 0.02)));
                    if (exactSky && rr.x < 1e29)
                        surfaceShare += ((k & 1) == 1 ? pf.x : 1.0 - pf.x) * ((k >> 1) == 1 ? pf.y : 1.0 - pf.y) * texelFetch(u_ExactPrevShare, q, 0).r;
                }
                // 336: if in the previous frame there was a clear surface share at the history's place of a pixel that is fully sky this frame by
                // the exact depth (the pixel of a cube edge pulling back / slowing down), the history carries that surface's colour: it counts as
                // a disocclusion. A little sky in the previous pixel used to make the history count as valid: the first column after the
                // disoccluded columns kept the dirty history, and while walking sideways it left a dotted dark line 1-3 pixels beside the
                // silhouette, and at a 1.5 scale a vertical comb on every third column. The sky row right above the wall top (a partial upper row
                // enters the footprint with head bob) carries a small share and is not affected
                // The share that comes here with the surface's own motion: the surface point with the largest share in the footprint in the
                // previous frame is projected into this frame, and the share at the pixel's source in the previous frame along that motion is the
                // "incoming" share. The fixed samples of the exact depth may miss a thin post this frame (the post falls between two samples): if
                // the post still comes here with its own motion its history is valid. Only if the surface really pulled back (no incoming share)
                // does it count as a disocclusion
                // If an internal sample inside the pixel hit a surface (a thin post between the exact depth's samples) the pixel does not count
                // as sky
                if (exactSky && !inBoxSurface && surfaceShare >= 0.15)
                {
                    float bestW = 0.0, bestD = 0.0;
                    ivec2 bestQ = p0;
                    for (int k = 0; k < 4 * cqLoopOne; ++k)
                    {
                        ivec2 q = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
                        vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
                        float w = ((k & 1) == 1 ? pf.x : 1.0 - pf.x) * ((k >> 1) == 1 ? pf.y : 1.0 - pf.y) * texelFetch(u_ExactPrevShare, q, 0).r;
                        if (rr.x < 1e29 && w > bestW)
                        {
                            bestW = w;
                            bestD = rr.x;
                            bestQ = q;
                        }
                    }
                    float arriving = 0.0;
                    bool movedConfirmed = false;   // the surface is visible in the exact depth where it is projected this frame
                    if (bestW > 0.0)
                    {
                        vec2 quv = (vec2(bestQ) + 0.5) / vec2(psz);
                        vec4 sw = u_PrevInvViewProj * vec4(quv * 2.0 - 1.0, u_ProjZ.y / bestD - u_ProjZ.x, 1.0);
                        sw /= sw.w;
                        vec4 sn = u_ViewProjNow * sw;
                        if (sn.w > 0.0)
                        {
                            vec2 nuv = sn.xy / sn.w * 0.5 + 0.5;
                            vec2 auv = v_UV - (nuv - quv);
                            ivec2 esz = textureSize(u_ExactRange, 0);
                            ivec2 np = ivec2(floor(nuv * vec2(esz)));
                            for (int k = 0; k < 9 * cqLoopOne; ++k)
                            {
                                vec2 er = texelFetch(u_ExactRange, clamp(np + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), esz - 1), 0).rg;
                                movedConfirmed = movedConfirmed || (er.x < 1e29 && sn.w >= er.x * 0.97 - 0.02 && sn.w <= er.y * 1.03 + 0.02);
                            }
                            vec2 ap = auv * vec2(psz) - 0.5;
                            ivec2 a0 = ivec2(floor(ap));
                            vec2 af = ap - vec2(a0);
                            for (int k = 0; k < 4 * cqLoopOne; ++k)
                            {
                                ivec2 q = clamp(a0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
                                vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
                                if (rr.x < 1e29 && abs(rr.x - bestD) < 0.05 * bestD + 0.05)
                                    arriving += ((k & 1) == 1 ? af.x : 1.0 - af.x) * ((k >> 1) == 1 ? af.y : 1.0 - af.y) * texelFetch(u_ExactPrevShare, q, 0).r;
                            }
                        }
                    }
                    // If the surface pulled back it is a disocclusion: the incoming share is less than the share in the history and the surface
                    // is really visible where it is projected this frame (the surface of a receding edge is visible inside the cube). If the
                    // fixed samples of the exact depth miss a thin surface like a post this frame, it is not visible where it is projected
                    // either: then the history is kept (it used to be dropped and restarted with only sky samples, and the post faded every few
                    // frames)
                    // If no surface comes, the history is dropped; on a partly receding edge (the incoming share less than the one in the
                    // history) it must be confirmed that the surface is visible at its new place (if the thin post was missed the share looks
                    // reduced). Except the 2-pixel border of the screen (the source is off screen)
                    const bool insideBorder = all(greaterThanEqual(v_UV, 2.0 * u_OutTexel)) && all(lessThanEqual(v_UV, 1.0 - 2.0 * u_OutTexel));
                    if (insideBorder && (arriving < 0.03 || (movedConfirmed && arriving + 0.05 < surfaceShare)))
                        exactValid = false;
                }
                prevUV = puv;
            }
        }
    }
    // Disocclusion: the place of its own point in the previous frame with its own motion (not the motion of the nearest depth: a
    // background pixel at a cube's edge took the cube's motion and pulled its history from the cube, and a blue trail stayed behind
    // the cube while walking sideways)
    // With the exact depth's answer (exactTrack) none of the test below is needed
    bool revealed = exactTrack && !exactValid;
    if (!exactTrack)
    {
        vec4 cWorld = u_InvViewProj * vec4(cUV * 2.0 - 1.0, cDepth * 2.0 - 1.0, 1.0);
        cWorld /= cWorld.w;
        vec4 cPrev = u_PrevViewProj * cWorld;
        vec2 cNow = cUV - u_JitterUV;
        vec2 cPrevUV = cPrev.xy / cPrev.w * 0.5 + 0.5;
        float cPrevW = cPrev.w;
        if (velocityNear)
        {
            vec4 ov = texelFetch(u_Velocity, cTex, 0);
            if (ov.x < 5000.0)
            {
                cPrevUV = cNow - ov.xy;
                cPrevW = cW;
            }
        }
        // For a sky pixel, if the occluder is still next to it (as far as the 3x3's nearest surface) it must shift at least 2
        // internal pixels (head bob)
        float nearW = closest < 1.0 ? ViewW((vec2(closestTex) + 0.5) * u_InTexel, closest) : 1e9;
        float occW = 1e9;
        float shiftPx = cPrev.w > 0.0 ? RevealShift(cNow, cPrevUV, cPrevW, inSize, occW) : -1.0;
        bool occluderAdjacent = cDepth >= 1.0 && occW >= nearW * 0.85 - 0.05;
        // 342: a sky pixel in the silhouette band of a front object (the occluder as near as the 3x3's nearest surface: within the radius
        // of the dilated velocity) does not count as a disocclusion and takes its history with the front object's motion (like FSR 2's
        // dilated depth / velocity and native TAA's "all 9 samples are sky" condition): the edge's softened profile slides with the front
        // object, and right beyond the edge it was sky in the previous frame too. The band's pixels used to take their history with their
        // own (sky) motion from the wall's old place and count as a disocclusion, and their history was dropped every frame; since which
        // pixel was dropped depended on the internal resolution's steps, the top edge of the wall looked serrated like a raw internal
        // resolution staircase while walking sideways (staircase residue 0.29 px; native TAA 0.11, FSR 2 0.12)
        // The sky beyond the band (the occluder far away) and a non-sky background (335: the wall the pyramid uncovers) as before
        revealed = shiftPx >= 1.0 && !occluderAdjacent;
        // 335: a background pixel at the edge of a front face (its own surface is not the nearest surface; except a thin gap) takes its
        // history with its own surface's motion too (like the disocclusion test). Taking it with the nearest surface's motion brought the
        // history from the front face's old place, i.e. from the front face's colour: while running sideways fast, blue lines and the old
        // silhouette stayed on the wall the pyramid uncovered in the frames after the disocclusion
        // Only when the two motions differ by at least 1 internal pixel (the velocity the disocclusion test sees): with slower parallax
        // (jumping) no disocclusion is seen, and the history taken with its own motion falls on the front face's old place; the nearest
        // surface's motion gives the same point right beside the edge
        if (!onClosestSurface && !enclosedGap && !occluderAdjacent && u_CameraStill == 0 && cPrev.w > 0.0 && length(((cNow - cPrevUV) - velocity) * inSize) >= 1.0)
        {
            vec2 ownPrev = v_UV - (cNow - cPrevUV);
            if (all(greaterThanEqual(ownPrev, vec2(0.0))) && all(lessThanEqual(ownPrev, vec2(1.0))))
            {
                prevUV = ownPrev;
                ownMoved = true;   // there used to be no braces: it was marked even when the source was off screen
            }
        }
    }
    // The place an object left (324, the same as 291 / 292 in TAA): the pixel is now on a static surface (no object velocity) and it or
    // its 3x3 neighbour was under an object in the previous frame (w = 2 in the motion vector pass, and no object there now: the old
    // place of a target board that lifted / tipped over, what is behind a deleted or dragged object). The history carries that object's
    // colour: it is dropped, the accumulation starts from scratch. With TAA + NIS (TAAU), when a hit target lifted, line-by-line trails
    // of the board's edges stayed on the wall behind it
    bool vacated = false;
    if (velocityNear)
    {
        ivec2 vsz = textureSize(u_Velocity, 0);
        ivec2 vc = clamp(ivec2((vec2(cTex) + 0.5) * u_InTexel * vec2(vsz)), ivec2(0), vsz - 1);
        // In an edge pixel tracked with an exact velocity the previous coverage mark belongs to the same object (the history comes
        // from the edge's previous place): not dropped
        if (texelFetch(u_Velocity, vc, 0).x >= 5000.0 && !exactObject)
            for (int i = 0; i < 9 && !vacated; ++i)
            {
                vec4 nv = texelFetch(u_Velocity, clamp(vc + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), vsz - 1), 0);
                vacated = nv.w > 1.5 && nv.w < 2.5 && nv.x >= 5000.0;
            }
    }
    // 361: a sliding thin object (a post between the internal samples) is still here: the exact depth shows a thin near surface the 3x3
    // does not represent. Not vacated; its history is taken from its own previous place in the previous frame's exact depth (below)
    bool moverMissed = vacated && (missedNear || footMissed);
    if (moverMissed)
        vacated = false;
    // 324: a static surface in a moving object's shadow volume: the shadow slides, the history is not held / kept with a widened box
    // (the edge of the shadow of a lifting target stayed dotted with the jitter samples); clipped tightly like the shadow box path in
    // TAA
    // If any internal sample of the 3x3 is in the shadow volume (291): in an edge pixel (between the wall top and the shadowed ground
    // beyond) the centre sample falls on the surface beyond, the shadow of the deleted cube in the pixel's history was not kept out,
    // and it was not clipped since there was dark ground in the neighbourhood
    bool movingShadow = false;
    // 386: the box test once at the internal resolution (MovingShadowMask.cqsh: the same formula, sky 0); here the 3x3's
    // mask is read. The 3x3's mean sun shadow too (below)
    float shadowNow = 1.0;
    if (u_ShadowBoxCount > 0)
    {
        shadowNow = 0.0;
        for (int i = 0; i < 9 * cqLoopOne; ++i)
        {
            vec4 mk = texelFetch(u_InternalMask, clamp(base + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), inMax), 0);
#ifndef CQ_TAAU_NO_OBJECT
            movingShadow = movingShadow || mk.r > 0.5;
#endif
            shadowNow += mk.a;
        }
        shadowNow /= 9.0;
    }
    if (u_HasSunNow == 1 && g_Sun)
        movingShadow = false;   // the history and the samples are free of it
    // 334 / 329: edge parallax (as in native TAA). While the camera moves (jumping, sliding sideways) the 3x3's nearest and farthest
    // surfaces slide at different speeds on screen; the back side of the edge opens or closes a little every frame. Since the flicker
    // hold and the wide box (the trusted path) kept the history there with a high weight without clipping it, the edge lagged behind:
    // while jumping, the top edge of the far wall and the step corners of the pyramid left a double / ghost edge (the disocclusion test
    // does not see an opening slower than 1 pixel or a depth difference below 15 %). If the two motions differ by more than 0.06 output
    // pixels these two paths close. A thin gap (between the cubes: surrounded on both sides by the nearest surface, i.e. by front faces
    // at the same distance) slides with the front faces and does not count as parallax even if its inside looks deep
    float parallaxPx = 0.0;
    const bool exactConfirmed = exactTrack && exactValid;   // the history's surface is confirmed: the parallax of the 3x3 is not asked for
    if (closest < 1.0 && farthest > closest && !objectVelocity && u_CameraStill == 0 && !exactConfirmed)
    {
        vec2 farUV = (vec2(farTex) + 0.5) * u_InTexel;
        vec4 qb = u_InvViewProj * vec4(farUV * 2.0 - 1.0, farthest * 2.0 - 1.0, 1.0);
        vec4 pb = u_PrevViewProj * (qb / qb.w);
        if (pb.w > 0.0 && prevClip.w > 0.0)
            parallaxPx = length(((closestUV - (prevClip.xy / prevClip.w * 0.5 + 0.5)) - (farUV - (pb.xy / pb.w * 0.5 + 0.5))) / u_OutTexel);
    }
    if (parallaxPx >= 0.06)
    {
        float cwN = ViewW(closestUV, closest);
        bool nr[8];
        const ivec2 axisOff[8] = ivec2[](ivec2(-1, 0), ivec2(1, 0), ivec2(0, 1), ivec2(0, -1), ivec2(2, 0), ivec2(-2, 0), ivec2(0, -2), ivec2(0, 2));
        for (int k = 0; k < 8 * cqLoopOne; ++k)
        {
            ivec2 t = clamp(cTex + axisOff[k], ivec2(0), inMax);
            float ad = CQ_SCENE_DEPTH(texelFetch(u_Depth, t, 0).r);
            nr[k] = ad < 1.0 && abs(ViewW((vec2(t) + 0.5) * u_InTexel, ad) - cwN) < 0.02 * cwN + 0.02;
        }
        // nr: 0 left1, 1 right1, 2 up1, 3 down1, 4 right2, 5 left2, 6 down2, 7 up2
        bool enclosed = ((nr[0] || nr[5]) && (nr[1] || nr[4])) || ((nr[2] || nr[7]) && (nr[3] || nr[6]));
        if (enclosed)
            parallaxPx = 0.0;
    }
    // If the previous frame's depth at the place the history comes from does not match the expected distance (the history belongs to
    // another surface: an opening / closing edge) the history is not trusted (native TAA does the same check with the depth kept in
    // the history). It is enough for one of the previous depth's 2x2 footprint to match (the jitter position difference)
    bool historyDepthOk = !exactTrack || exactValid;   // the exact depth instead of the previous frame's internal-resolution depth
    if (!exactTrack && u_HasPrevDepth == 1 && u_CameraStill == 0 && !objectVelocity && closest < 1.0 && prevClip.w > 0.0)
    {
        ivec2 psz = textureSize(u_PrevDepth, 0);
        vec2 pp = prevUV * vec2(psz) - 0.5;
        ivec2 p0 = ivec2(floor(pp));
        // Tolerance: 3 % of the distance + the surface's distance change per internal pixel x 1.5 (on ground seen at a grazing angle
        // neighbouring rows may differ by metres; the previous depth was sampled at the previous frame's jitter position)
        float slopeW = farthest > closest ? 0.5 * (ViewW((vec2(farTex) + 0.5) * u_InTexel, farthest) - curW) : 0.0;
        float tolW = 0.03 * prevClip.w + 0.02 + 1.5 * slopeW;
        historyDepthOk = false;
        for (int k = 0; k < 4 * cqLoopOne; ++k)
        {
            ivec2 pt = clamp(p0 + ivec2(k & 1, k >> 1), ivec2(0), psz - 1);
            float pd = CQ_SCENE_DEPTH(texelFetch(u_PrevDepth, pt, 0).r);
            float pw = pd >= 1.0 ? 1e9 : ViewW((vec2(pt) + 0.5) / vec2(psz), pd);
            historyDepthOk = historyDepthOk || abs(pw - prevClip.w) < tolW;
        }
    }
    bool parallaxEdge = parallaxPx >= 0.06;
    bool velAmbiguous = parallaxEdge || !historyDepthOk;
    // 352: ExactFill's Lanczos-3 sample, if the history's place was computed the same as its (tracking with the exact depth or the camera
    // motion of the nearest depth); otherwise Catmull-Rom
    vec4 exHist = u_HasExactHist == 1 ? texelFetch(u_ExactHist, outPix, 0) : vec4(0.0);
#ifdef CQ_TAAU_QUIET
    if (exHist.a > 4.5)
        exHist.a -= 4.0;   // a plain pixel in a region with others
#endif
    // 401: a = 3: the same place, sampled from the surface's own history pixels only (the sky is in the footprint)
    bool useExHist = exactTrack ? (exHist.a > 0.5 && (exHist.a < 1.5 || exHist.a > 2.5)) : (exHist.a > 1.5 && exHist.a < 2.5 && !objectVelocity && !closestMoved && !ownMoved);
    vec3 history = useExHist ? max(exHist.rgb, vec3(0.0)) : (objectNear ? SampleHistoryLanczos(prevUV) : SampleHistory(prevUV));
    // 367: distance fog grows with the camera's distance; the history still carries the previous camera's fog amount. Flying back, the
    // pyramid's faces gained ~0.3 levels of fog per frame and the history (blended over ~8 frames) lagged behind: the faces were ~2 levels
    // darker while moving and brightened for half a second after stopping (SSAA without temporal filtering does not change). The history
    // gets the display-space change of the surface it follows: the exact depth's surface (both surfaces by their coverage on a two-surface
    // pixel), else the closest sample of the 3x3 (the default reprojection)
    if (u_HasFogDelta == 1)
    {
        float fogTarget[2] = float[2](exactOk && exactMixed ? min(dF, 1e9) : (exactTrack ? (exactSky ? 1e9 : exactW) : -1.0), min(dN, 1e9));
        vec3 fogD[2] = vec3[2](texelFetch(u_FogDelta, closestTex, 0).rgb, vec3(0.0));
        for (int g = 0; g < 2 * cqLoopOne; ++g)
        {
            if (fogTarget[g] < 0.0 || (g == 1 && !(exactOk && exactMixed)))
                continue;
            float best = 1e30;
            int bestK = 4;
            for (int k = 0; k < 9 * cqLoopOne; ++k)
            {
                float e = abs(wz[k] - fogTarget[g]);
                if (e < best)
                {
                    best = e;
                    bestK = k;
                }
            }
            fogD[g] = texelFetch(u_FogDelta, clamp(base + ivec2(bestK % 3 - 1, bestK / 3 - 1), ivec2(0), inMax), 0).rgb;
        }
        history = max(history + (exactOk && exactMixed ? mix(fogD[0], fogD[1], fNear) : fogD[0]), vec3(0.0));
    }
    // (a moving object's history comes from another place: it keeps its colour)
    if (u_HasSunNow == 1 && g_Sun)
        history /= objectVelocity ? SunNow() : SunBefore();
    // The history's alpha is the state: 64 x (2 x the accumulated sample weight, 0..31) + 2 x the flicker score (0..16) + the history was
    // outside the box last frame
    vec2 outSize = 1.0 / u_OutTexel;
    float stateRaw = max(texelFetch(u_History, clamp(ivec2(prevUV * outSize), ivec2(0), ivec2(outSize) - 1), 0).a, 0.0);
    // 386: in a scaled history the state channel is a mix of the neighbouring pixels' codes: accumulated weight 2 (new samples gain weight
    // fast, the scaled soft history does not stay long), no flicker / motion flags
    if (u_HistoryCarry == 1)
        stateRaw = 256.0;
    // 334: in the previous frame there was a moving object in this point's 2x2 history footprint (bit 8192 of the state; native TAA's
    // movedBefore): as the object's edge passed, the jitter moved the object in and out of the pixel's box, the flicker counter filled,
    // and when the object left the flicker hold left the old edge in place. Even while the camera was still, a faint second board
    // showed behind the moving target board ("a double board" while jumping)
    vec2 h0 = clamp(floor(prevUV * outSize - 0.5), vec2(0.0), outSize - 1.0);
    bool movedBefore = u_HistoryCarry == 0 && any(greaterThanEqual(textureGather(u_History, (h0 + 1.0) * u_OutTexel, 3), vec4(8191.5)));
    float stateBefore = WithoutGap(mod(stateRaw, 8192.0));
    float accBefore = floor(stateBefore / 64.0 + 1e-3);
    float lowBefore = stateBefore - 64.0 * accBefore;
    float flickerBefore = floor(lowBefore * 0.5 + 1e-3);
    lowBefore -= 2.0 * flickerBefore;
    bool outsideBefore = lowBefore > 0.5;
    accBefore = 0.5 * (accBefore + clamp((outsideBefore ? lowBefore - 1.0 : lowBefore) / kStateFraction, 0.0, 1.0));
    // 349: the particle coverage is the largest of the 3x3 (as in native TAA; a 0.003 threshold): this frame's colour is taken with
    // the 3x3 filter, the faint edge of the smoke contributes to the neighbouring pixels too. It used to be only the centre sample
    // and a 0.02 threshold: the faint edge of the muzzle smoke (yellowed by the flash light) went into the history without counting
    // as particles, the flicker hold kept it, and in rapid fire crescent / arc trails stayed on the ceiling
    float reactiveNow = 0.0;
    if (u_HasReactive == 1)
        for (int k = 0; k < 9 * cqLoopOne; ++k)
            reactiveNow = max(reactiveNow, texelFetch(u_InternalMask, clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax), 0).g);
    bool reactive = reactiveNow > 0.003;
    // 361: history of a sliding thin object: of the camera reprojection and its 8 neighbours, the previous-frame pixel with the largest share
    // of a surface at the same distance (the object's velocity is unknown, none of its samples is in this frame's 3x3; the history taken
    // with the floor's motion did not contain the post, and a sliding target's post vanished every few frames while jumping). Only where a
    // moving object left a trace in the previous frame (w = 2 mark or the history's motion flag): a still thin object never takes this path
    // 361: also a thin near surface missed in this AND the previous frame (no trace of a moving object then: neither frame's samples hit it). A
    // target's post sliding ~0.15 output pixels a frame in front of the wall with the camera still went the still-camera way in those frames:
    // its history stayed where the post was and was averaged with frames without it, and the post faded almost completely while sliding
    // (SSAA and native TAA show it sharp). The pixel of the previous exact depth with the largest share of the surface is the post's
    // previous place; for a still post it is its own pixel (the same history as before)
    bool missedTrack = false;
    if ((moverMissed || missedNear) && !slides && !reactive && u_HasExactPrev == 1)
    {
        float zN = u_ProjZ.y / erAll.x - u_ProjZ.x;
        vec4 mw = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, zN, 1.0);
        mw /= mw.w;
        vec4 mp = u_PrevViewProj * mw;
        if (mp.w > 0.0)
        {
            ivec2 psz = textureSize(u_ExactPrevRange, 0);
            vec2 pp = (mp.xy / mp.w * 0.5 + 0.5) * vec2(psz) - 0.5;
            ivec2 p0 = ivec2(floor(pp + 0.5));
            float bestS = -9.0, bestShown = 0.0, bestShare = 1.0;
            ivec2 bestQ = p0;
            for (int k = 0; k < 9 * cqLoopOne; ++k)
            {
                ivec2 q = p0 + ivec2(k % 3 - 1, k / 3 - 1);
                if (any(lessThan(q, ivec2(0))) || any(greaterThan(q, psz - 1)))
                    continue;
                vec2 rr = texelFetch(u_ExactPrevRange, q, 0).rg;
                if (rr.x > 1e29 || abs(rr.x - mp.w) > 0.03 * mp.w + 0.02)
                    continue;
                float share = rr.y <= rr.x * 1.02 + 0.02 ? 1.0 : texelFetch(u_ExactPrevShare, q, 0).r;
                // Liste 1 item 1: the ground right behind the foot of a post is within the tolerance too and covers its pixel whole, so it used to win
                // over the post (light dots at the foot): the nearer in depth goes first
                float shown = share - 0.1 * length(vec2(q) - pp);
                float sc = shown - 4.0 * abs(rr.x - mp.w) / (0.03 * mp.w + 0.02);
                if (sc > bestS)
                {
                    bestS = sc;
                    bestQ = q;
                    bestShare = share;
                    bestShown = shown;
                }
            }
            if (bestShown > 0.3)
            {
                // Weighted by how much of the surface this pixel covers against that pixel (the exact depth's shares): a pixel covering only
                // part of the post took the post's darkest previous pixel whole
                float shareNow = erAll.y <= erAll.x * 1.02 + 0.02 ? 1.0 : texelFetch(u_ExactShare, outPix, 0).r;
                history = mix(history, max(texelFetch(u_History, bestQ, 0).rgb, vec3(0.0)) / SunNow(), clamp(shareNow / max(bestShare, 0.05), 0.0, 1.0));
                missedTrack = true;
                // Liste 1 item 1: at the foot of a sliding post the ground right behind it is within the surface groups' tolerance: its sample counted
                // as the post and the tracked history was clipped to the ground's colour (light dots in the post)
                if (moverMissed && u_CameraStill == 0)
                    exactRecon = false;
            }
        }
    }
    // Variance clipping (mean ± 1.25 deviation ∩ min / max), channel by channel
    vec3 mean = m1 / 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3(0.0)));
    vec3 lo = max(mean - 1.25 * sigma, mn);
    vec3 hi = min(mean + 1.25 * sigma, mx);
    if (exactRecon)
    {
        lo = exLo;
        hi = exHi;
    }
    // 334: in a two-surface pixel (the edge row of a thin sky strip, between the cubes) the history's near / far surface share is
    // clamped to the exact depth's coverage: the history is projected onto the line between the two surfaces' colours, and its
    // position there may deviate from this frame's coverage by at most 0.12; the component perpendicular to the line (texture detail)
    // is kept. Since the clip box contained both colours it did not restrict the edge's previous place: while jumping the strip's
    // edge rows carried the previous frame's bridge colour and the strip looked thin / dark
    if (exactRecon && exactMixed)
    {
        vec3 a = RGBToYCoCg(exCF);
        vec3 d = RGBToYCoCg(exCN) - a;
        float dd = dot(d, d);
        if (dd > 1e-4)
        {
            vec3 hy = RGBToYCoCg(history);
            float t = dot(hy - a, d) / dd;
            float tc = clamp(t, fNear - 0.12, fNear + 0.12);
            history = max(YCoCgToRGB(hy + (tc - t) * d), vec3(0.0));
        }
    }
    vec3 historyY = RGBToYCoCg(history);
    // Flicker hold (as in TAA): detail thinner than a pixel (between the cubes) coincides with a low-resolution sample only in some
    // frames of the jitter; the history stays inside the box every other frame and outside it the other frames. Such an
    // intermittently deviating pixel is not clipped (it flickered while walking); a history that changed once or stays outside all
    // the time is clipped
    bool outsideNow = any(lessThan(historyY, lo - vec3(0.01))) || any(greaterThan(historyY, hi + vec3(0.01)));
    // Not held on a silhouette against the sky: holding the history while the edge slides left the top of the far wall stepped
    // In a shadow volume only a pixel whose light really changes (its history outside this frame's range: the ground the deleted
    // cube's shadow lifted from) is updated fast. Every pixel in the volume used to be drawn with weak accumulation for 8 frames:
    // since the volume stretches in the sun direction and covers the wall, after deleting, the wall's tile lines and top edge
    // flickered and showed as white lines (291)
    // The box is conservative (the caster's whole bounds swept toward the sun): most of its pixels keep their light. Where the history carries the
    // previous frame's 3x3 sun shadow (ShadowOut), only a pixel whose sun shadow changed counts (as native TAA's shadow state): every pixel of the
    // volume used to accumulate faster (at least 20 % a frame) and, when its history left the box, was clipped tightly and taken at half weight; the
    // texture detail around a moving object flickered with the jitter. Without the previous value (the first frame of the volume) as before
    float shadowDelta = 1.0;
    if (movingShadow && u_HasShadowFactor == 1 && u_HasShadowHistory == 1)
    {
        float before = texelFetch(u_ShadowHistory, clamp(ivec2(prevUV * outSize), ivec2(0), ivec2(outSize) - 1), 0).r;
        if (before > 1.5)
            shadowDelta = abs(shadowNow - (before - 2.0));
    }
    bool shadowChanged = movingShadow && outsideNow && shadowDelta > 0.08;
    bool shadowMoving = movingShadow && shadowDelta > 0.02;
    float flicker = (moving || objectNear || movedBefore || reactive || skyNear || vacated || shadowChanged) ? 0.0 : clamp(flickerBefore - 1.0 + ((outsideNow != outsideBefore) ? 6.0 : 0.0), 0.0, 16.0);
    if (velAmbiguous)
        flicker = 0.0;   // like native TAA: on edge parallax / an inconsistent history the flicker counter starts from scratch
    // Only a thin line is held: this frame's 3x3 is smooth (the detail was missed this frame) or the history is far outside the
    // box's range. At the edge of two large surfaces (where the wall touches the ground) the 3x3 contains both colours; holding
    // the step pattern there while it slid left the edge stepped
    float rangeY = mx.x - mn.x;
    float excessY = max(max(lo.x - historyY.x, historyY.x - hi.x), 0.0);
    // A young pixel (the first few frames after a disocclusion: accumulated weight below 4) is not held and does not take the trusted
    // path: the jittered value of the first frame stayed with the wide box and a high weight, and left a vertical comb pattern in the
    // sky / wall opened behind the cube
    bool young = u_CameraStill == 0 && accBefore < 3.99;
    // What is held is missed thin brightness detail (between the cubes, a wall line): it has the same tone as the neighbourhood. If the
    // history's tone (Co / Cg) is outside this frame's 3x3 tone range it is a smeared colour of another surface and is not held (335: while
    // running sideways fast blue vertical lines stayed on the wall the pyramid uncovered)
    bool foreignTone = any(lessThan(historyY.yz, mn.yz - vec2(0.03))) || any(greaterThan(historyY.yz, mx.yz + vec2(0.03)));
    bool hold = flicker >= 8.0 && (rangeY < 0.06 || excessY > rangeY) && viewTurn < 0.008 && !young && !vacated && !velAmbiguous && !foreignTone && !movedBefore
                && !exactRecon;   // 334: the clip range of a pixel with exact depth is its surfaces' own range (no flicker hold needed)
    // A slowly sliding trusted surface (between the cubes while walking back and forth, the trusted path in TAA): the clip box is
    // wide, the history weight high; a narrow box clipped the thin gap in the missed frames and made it blink while walking back
    float speedPx = length(velocity * inSize);
    // The wide box only if the pixel's own surface is the 3x3's nearest surface (329): the history of a background pixel at a front face's
    // edge (the sky / wall beside the cube) comes with the front face's motion, i.e. from the front face's old place; the wide box did not
    // clip that colour, and faint lines stayed in the sky behind the cube while walking sideways
    // The sky never takes the trusted path (like native TAA; onClosestSurface is wrong on the sky): a colour smeared onto a sky pixel as a
    // cube's edge passed faded slowly with the wide box and 96 % weight when the cube moved away, and a vertical comb stayed in the clouds
    // behind the cube while walking sideways
    // A moving object left this pixel (it was in the history's 2x2 footprint in the previous frame, there is none in the 3x3 now): its colour
    // is in the history (the background's own accumulation weight and the edge's share of the object). No trusted wide box, no margin of
    // the still camera and a short accumulation: after releasing the aim the camera-attached pistol's outline stayed behind it as thin dashed
    // lines (the field-of-view hold, the still camera's margin and the flicker hold kept them; ads_fire_trail's TAA + NIS 1.5 -> 0.5 pixels
    // off per frame)
    // A thin object the exact depth still shows here (a post the internal samples missed in this jitter phase) has not left
    bool moverLeft = movedBefore && !moving && !objectNear && !objectVelocity && !vacated && !exThin && !missedTrack && !slides;
    float slowTrust = (moving || reactive || objectVelocity || moverLeft || shadowChanged || u_CameraStill == 1 || young || !historyDepthOk || !onClosestSurface || exactRecon) ? 0.0 : (1.0 - smoothstep(1.5, 3.0, speedPx)) * (1.0 - smoothstep(0.003, 0.006, viewTurn));
    // While the camera is still: when the history was clipped to this low-resolution 3x3's range every frame, the detail
    // accumulated at the output resolution was erased (the upscaling stayed blurry). The box widens by a small margin (a large
    // change, the muzzle flash light, is still clipped)
    // The AR camera picture behind the scene changes every frame also while the camera is still: neither it nor an edge against it settles (the
    // unclipped history of an edge pixel gathered blue and yellow dots from the bars passing behind a cube)
    bool settle = u_CameraStill == 1 && !moving && !reactive && !shadowChanged && !(u_LiveBackground == 1 && skyNear);
    // While the camera is still, a nearer surface the previous frame's exact depth showed in this output pixel is gone (only the surface that
    // was behind it is there now): a slowly sliding object left the pixel. Its colour was in the settled history (up to ~16 samples) and the
    // difference stayed inside the widened box, so a target's post sliding 0.16 pixels a frame left a 3-4 pixel dark trail behind it (SSAA has
    // none). The accumulation restarts there and the history is clipped without the margin and the flicker hold
    bool departed = false;
    if (settle && !slides && u_HasExact == 1 && u_HasExactPrev == 1 && erAll.x < 1e29 && erAll.y <= erAll.x * 1.02 + 0.02)
    {
        vec2 pr = texelFetch(u_ExactPrevRange, clamp(outPix, ivec2(0), textureSize(u_ExactPrevRange, 0) - 1), 0).rg;
        // The surface behind must be the same in both frames: the previous exact depth may be one drawn with another view (while the
        // camera is still the exact depth is drawn again only when the scene changes; after releasing the aim the last one drawn had the
        // aim's field of view, and the whole image restarted: ads_fire_trail's TAA + NIS floor lines 1.3 -> 3.0 pixels off per frame)
        departed = pr.x < erAll.x * 0.97 - 0.02 && abs(pr.y - erAll.y) < 0.02 * erAll.y + 0.02;
    }
    if (departed)
        accBefore = min(accBefore, 1.0);
    if (moverLeft)
        accBefore = min(accBefore, 2.0);
    vec3 historyBeforeClamp = history;
    // 352: no clipping while moving in a single-surface pixel whose history is confirmed from the same surface with the previous frame's
    // exact depth. A line thinner than an internal pixel (the texture line at the edge of the cubes) falls on no sample of the 3x3 in a
    // third of the jitter frames; clipped to the group's range it was erased in those frames, and while going back the gaps of the pyramid
    // were faint and flickered. Only when there is no depth jump above 5 % in the history's footprint (the previous frame's exact depth,
    // ±1.5 pixels) (the faces of side-by-side cubes; at an edge against the sky / a far background the Lanczos history carried the other
    // surface and shifted the wall top), when not magnifying (while going forward the history is lower resolution than this frame) and when
    // slow on screen (less than 2 internal pixels: the error grew on fast-sliding near ground)
    // Not where a moving object was in the history's footprint in the previous frame (the state's 8192 mark): the camera-attached pistol is
    // not in the exact depth, so after releasing the aim the background it left looked confirmed and kept the pistol's edge colour, thin
    // dashed lines along its previous outline (ads_fire_trail's TAA + NIS 1.3 -> 0.6 pixels off per frame)
    bool tracked = exactRecon && !exactMixed && u_CameraStill == 0 && exactTrack && exactValid && useExHist && !objectVelocity && !movedBefore && !reactive;
    // The footprint test itself is ExactHist's (it reads the same five places of the previous exact depth to find the sky): a + 0.125, a + 0.25 with a second surface within the 5 %
    bool sameSurface = tracked && exHist.a > 1.1 && exHist.a < 1.5;
    bool slow = tracked && speedPx < 2.0;
    float magnifyNow = (closest < 1.0 && prevClip.w > 0.0) ? max(prevClip.w / curW * u_ProjScale - 1.0, 0.0) : 0.0;
    bool verifiedHistory = sameSurface && slow && magnifyNow < 0.002;
    // 352 (third step): while going forward the gaps of the distant pyramid faded by half as soon as the camera started (the gap's darkness
    // went from SSAA's 0.93 to 0.43-0.56, and came back when stopping): far away the magnification is only ~1.5 % per frame, but the 0.2 %
    // threshold turned the clipping on. In a confirmed history magnifying little (< 2 %), if there is a second near surface in the footprint
    // (between the cubes: a depth difference of 0.5-5 %) only the dark direction is not clipped (the lower bound of the brightness opens to
    // the history): the light direction and the hue are clipped, the blur of the magnified history does not stay on the surfaces. No clipping
    // at all was tried: the gaps improved less, the error of the cube faces grew (1.03 -> 1.05)
    bool verifiedDark = sameSurface && slow && !verifiedHistory && exHist.a > 1.2 && magnifyNow < 0.02;
    // 401: beside the sky (the footprint holds it) the history above came from the surface's own history pixels (ExactHist a = 3,
    // no sky in it): it may stay darker than this frame's samples, as in verifiedDark. A thin dark rim of the surface next to the sky
    // (the target board's frame, 2/3 of an internal pixel at TAA + NIS) falls on none of the 3x3 samples in a third of the jitter
    // phases; clamped there, it turned light and flickered while climbing the ramp toward the board
    bool verifiedSkyEdge = slow && exHist.a > 2.5 && magnifyNow < 0.02;
    // 361: while the camera is still, the history of a thin near surface of the exact depth (a farther surface 2 pixels away on both sides:
    // a post, a wire, a thin bar) is not clamped; the exact depth shows the surface is still here, the dark value is its own. The surface is
    // thinner than an internal pixel: in some jitter phases no sample hits it, and in the phases that do it is mostly a single sample of the
    // 3x3 that the variance clip treats as an outlier, so the accumulated value was clamped to the floor (the post jumped from 50 to 90 every
    // 8 frames and came back slowly: distant target posts flickered even with the camera still, steady with SSAA). The silhouette of a large
    // object (the object itself on one side) is clamped as before
    bool thinHold = (settle && (exThin || slides) && !vacated && !reactive) || missedTrack;
    if ((!hold || departed) && !verifiedHistory && !thinHold)
    {
        vec3 pad = (settle && !departed && !moverLeft) ? vec3(0.06, 0.03, 0.03) : vec3(0.0);
        vec3 clo = mix(lo - pad, mean - 2.5 * sigma, slowTrust);
        if (verifiedDark || verifiedSkyEdge)
            clo.x = min(clo.x, historyY.x);
        vec3 chi = mix(hi + pad, mean + 2.5 * sigma, slowTrust);
        // While still a line thinner than an internal pixel lies between this frame's samples in some of the jitter's positions, and the range of the 3x3 took a share of its darkness each
        // time (a line of the floor 65 levels deep came out 45 deep). Where every one of the nine samples is what the history shows at its place, nothing changed: no limit
        bool same = false;
        if (settle && accBefore > 3.99 && (historyY.x < clo.x || historyY.x > chi.x))
        {
            same = true;
            for (int k = 0; k < 9 * cqLoopOne && same; ++k)
            {
                ivec2 t = clamp(base + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), inMax);
                vec3 off = abs(InputAt(t) - textureLod(u_History, (vec2(t) + 0.5) * u_InTexel - u_JitterUV, 0.0).rgb / SunBefore());
                same = max(off.r, max(off.g, off.b)) < kStillSame;
            }
        }
        if (!same)
            history = YCoCgToRGB(sameSurface || (settle && !departed && !moverLeft) ? ClampButLines(historyY, clo, chi, flicker) : clamp(historyY, clo, chi));
    }
    // Less trust in the history in fast motion and on a moving object; a small update if there is no sample near the
    // output pixel
    float speed = length(velocity * inSize);
    // While moving the history weight fell to 0.7 at 16 internal pixels a frame and over: walking back and forth, the dark thin features (the
    // posts of the targets, the shadows, the dark sides of the walls) changed 5.7 % of their pixels by more than 10 levels from one frame to the
    // next against SSAA's own change (native TAA 2.7 %). A floor of 0.85 (the clipping of a moving pixel is separate): 4.3 %, the whole
    // image's difference from SSAA unchanged
    float feedback = u_Feedback + (0.85 - u_Feedback) * clamp(speed / 16.0, 0.0, 1.0);   // (written out: see the accumulation below)
    // While still: the weighted mean of the samples since the camera stopped (each sample's weight is its closeness to the output pixel,
    // the accumulated weight at most 15.5). When the game starts / stops the history settles to this position's mean in half a second.
    // The update used to be a fixed 0.96 x closeness: output pixels with no sample falling near them changed slowly for 2 seconds (the
    // gaps between the cubes light at first, dark after a second or two). While moving the history counts as worth 4 samples (on stopping
    // the first frame does not jump to a single jittered frame)
    // 327 / 328: when only the field of view widens (releasing the aim) the history is resampled at a smaller scale and stays sharp: it
    // keeps its accumulated weight. Counted as 4 samples, the first still frames after the zoom took 1/5, 1/6 ... of a single jittered
    // sample each, and the gaps between the cubes (thinner than an internal pixel) blinked for ~0.3 s after releasing the aim
    float acc = u_MinifyHold == 1 ? clamp(accBefore, 4.0, u_AccCap) : 4.0;
    float alphaSettle = -1.0;
    bool settled = false;           // stillSum: the history and this frame's samples together
    vec3 stillSum = vec3(0.0);
    // 292: while the camera was still, a pixel whose history was just reset (where an object left / a disocclusion) accumulated with the
    // narrow filter and the weight of the nearest internal sample too: in the first frames every output pixel showed only its nearest
    // low-resolution sample, and the region looked dotted / hatched with stepped edges (the edge of the wall top when the preview cube was
    // pulled off the wall). While moving, as for a young pixel (329): the first 4 samples with the wide filter and the same weight in every
    // output pixel (1/2, 1/3, 1/4), then the accumulation goes on with the narrow filter
    // 366: the sample of a disoccluded / young pixel from the wide Gauss filter (sigma 0.9 output pixels): the Blackman-Harris approximation
    // (sigma 0.43) at a 1.5 scale is sharp in an output column falling near an internal sample and soft in between; since the first samples
    // of young pixels accumulated with a different sharpness column by column, a vertical comb pattern stayed in the sky the pyramid
    // uncovered while running sideways (the user's 32 and 34)
#ifdef CQ_TAAU_NO_OBJECT
    // Nearly every pixel here takes the still camera's filter: this one only in a young pixel. Both in every pixel took a sixth of this program
    if (accBefore < 3.99)
    {
        vec3 sumK = vec3(0.0);
        float wsumK = 0.0;
        for (int y = -1; y <= 1 * cqLoopOne; ++y)
        for (int x = -1; x <= 1 * cqLoopOne; ++x)
        {
            ivec2 t = clamp(base + ivec2(x, y), ivec2(0), inMax);
            vec3 c = max(texelFetch(u_Current, t, 0).rgb, vec3(0.0));
            vec2 d = (vec2(t) - inPos) * (u_InTexel / u_OutTexel);
            float w = exp(-2.7 * dot(d, d));
            sumK += c * w;
            wsumK += w;
        }
        current = sumK / max(wsumK, 1e-4);
    }
#endif
    vec3 currentWide = sumS / max(wsumS, 1e-4);
    // 336: the wide filter in the young / disoccluded frames of an output pixel that is fully sky by the exact depth uses only sky
    // samples: sigma 0.9 output pixels also gathered the internal samples of the wall below / the cube beside it, and the disoccluded sky
    // pixel settled dark
    if (exactSky && exactSingle && !inBoxSurface && wsumSky > 0.0)
        currentWide = sumSky / wsumSky;
    // 341: during a fast motion the history is resampled every frame and blurs; on stopping it counted as worth 4 samples, and since the
    // new narrow-filtered samples were added with equal weight, the wall top stayed blurry for half a second (the history's share 25 %
    // after 12 frames). On the first still frame this frame's narrow-filtered sample enters with at least half weight (below): the blurry
    // history's share halves, the accumulation goes on
    bool settleYoung = settle && accBefore < 3.99;
    if (settle && !settleYoung)
    {
        // Where two surfaces meet every sample stands for both, in the shares the exact depth knows: by the samples alone the share came in steps of the jitter's places, other ones in every
        // third column of the picture (a wall's top edge lay 0.065 pixels off a straight line, 0.044 with this)
        if (u_CameraStill == 1 && u_HasExact == 1 && u_StillCells > 0 && erAll.x < 1e29 && erAll.y > erAll.x * 1.02 + 0.02 && OneSurfaceEachSide(outPix, erAll))
            sumN += StillShares(erAll, inPos, base, stillCell, inMax);
        // (the weights of one frame can add up to less than nothing where only samples at the rim came: the history gets the sum, not a mean)
        float cap = slides ? kSlideCap : skyNear ? u_AccCapSky : u_AccCap;
        float kept = min(accBefore, cap);
        if (u_SettleReset == 1 && wsumN > 0.2)
            kept = min(kept, 0.6);
        stillSum = sqrt(max(history * history + (sumN - history * history * wsumN) / (kept + wsumN), vec3(0.0)));
        alphaSettle = max(wsumN / (kept + wsumN), 0.0);
        settled = true;
        current = wsumN > 0.1 ? sqrt(max(sumN / wsumN, vec3(0.0))) : history;
        acc = clamp(accBefore + wsumN, 4.0, cap);
    }
    else if (settleYoung)
    {
        alphaSettle = 1.0 / (accBefore + 1.0);
        acc = min(accBefore + 1.0, 4.0);
    }
    if (hold)
        feedback = max(feedback, 0.94);
    feedback += (max(feedback, 0.96) - feedback) * slowTrust;
    if (movingStrict || reactive)
        feedback = min(feedback, 0.5);
    // While getting closer the history is lower resolution than this frame (the same principle as TAA): the
    // weight is limited by the magnification ratio
    // When the field of view narrows (right-click aim, a scope) the image grows by the focal length ratio
    float magnify = (u_CameraStill == 0 && closest < 1.0 && !objectVelocity) ? max(prevClip.w / curW * u_ProjScale - 1.0, 0.0) : 0.0;
    if (magnify > 0.0)
        feedback = min(feedback, HistoryKept(magnify, kGrowthTAAU));
    float alpha = alphaSettle >= 0.0 ? max(alphaSettle, settled ? 0.0 : 0.002) : max((1.0 - feedback) * wmax, 0.02);
    // Liste 1 item 1: no sample of the 3x3 hit the thin object this frame: its history stays (each miss used to take a share of its darkness)
    if (missedTrack && u_CameraStill == 0)
        alpha = 0.0;
    // A young pixel accumulates with equal weights (each sample with its closeness to the output pixel): in a few frames it settles to the
    // mean of the jitter positions
    if (young && alphaSettle < 0.0)
    {
        // The weight does not depend on the nearest internal sample's distance (wmax), it is the same in every output pixel (329):
        // with magnification the output columns fall alternately near / far from the internal samples, and with the wmax weight
        // the disoccluded sky / wall settled at a different speed column by column and left a vertical comb pattern behind the
        // cube (the trail of the blue cubes while walking sideways)
        alpha = max(alpha, 1.0 / (accBefore + 1.0));
        acc = min(accBefore + 1.0, 4.0);
        // Liste 1 item 13: the internal frame interpolated with Catmull-Rom (a fully sky pixel by the exact depth: the sky-only wide filter, 336).
        // The wide Gauss (sigma 0.9 output pixels) took a third of the output resolution's detail away: after a fast turn (the Viewport, 400
        // degrees a second) nearly all of the newly seen image was young, its fine detail at 0.2 of SSAA's while turning, and on stopping it
        // came back over ~25 frames (the 341 blur, the high frequency 0.945-0.958 of the settled image depending on the jitter phase). Catmull-Rom
        // interpolates: the same sharpness at every output column, so the comb of the 1.5 scale (366, the reason for the wide filter) does not
        // come back
        // At a depth edge the exact depth's surfaces instead (exactRecon: a two-surface pixel mixed by its exact share, a one-surface pixel from
        // its own surface's samples): Catmull-Rom over both surfaces left single dark dots along the wall top against the sky while walking
        // sideways (strafe_edge_sky_dots_nis 1.84 -> 2.06)
        if (exactSky && exactSingle && !inBoxSurface && wsumSky > 0.0)
            current = currentWide;
        else if (exactRecon && (exactMixed || wN < wsum * 0.999))
            current = exactMixed ? mix(exCF, exCN, fNear) : exCN;
        else
            current = CurrentCatmullRom(inPos, inMax);
    }
    // 366: when the whole 3x3 is sky, while moving the sample is from the wide Gauss filter and the weight is the same in every output pixel
    // (not depending on the nearest internal sample's distance): in the sky there is no detail to gain from weighting the near sample; at a
    // 1.5 scale the columns fall alternately near / far, so even after the young phase they settled at a different speed column by column, and
    // the comb pattern in the disoccluded sky stayed a little longer
    else if (closest >= 1.0 && u_CameraStill == 0 && alphaSettle < 0.0 && !vacated)
    {
        alpha = max(1.0 - feedback, 0.02);
        current = currentWide;
    }
    // A pixel in the volume whose light changes a little (the border of the old shadow, a difference staying inside the clip
    // box): the flicker protection and the narrow filter are kept, only the accumulation speeds up a little (otherwise the
    // border stayed dark for 20 frames)
    if (shadowMoving && !shadowChanged && !vacated)
        alpha = max(alpha, 0.2);
    if (shadowChanged && !vacated)
    {
        // 291: the shadow volume of a moving / deleted object: while the volume lasts (8 frames for a deleted caster) this frame enters
        // with at least half weight, the residue is erased in a few frames. With only tighter clipping, in an edge pixel (the wall top
        // and the shadowed ground beyond) the deleted cube's shadow stayed in the history and faded as a thin dark line for half a second
        // with the high accumulation weight. The accumulation weight is not reset: when the volume ended, the "camera still" path gave a
        // high weight to a single narrow-filtered frame and showed the edge dotted
        alpha = max(alpha, 0.5);
        flicker = 0.0;
    }
    if (vacated)
    {
        // The history the object left is dropped: this frame's sample (with the wide filter), the accumulation restarts (it settles with
        // equal weights as a young pixel)
        history = currentWide;
        current = currentWide;
        alpha = 1.0;
        acc = 1.0;
        flicker = 0.0;
    }
    else if (revealed)
    {
        // The history belongs to the occluder: dropped, starting with this frame's (wide-filtered, soft) value; in the following frames it
        // settles with equal weights as a young pixel. The occluder's colour used to be clipped to its own surface's range and kept at 40
        // %: the clipped colour (blue cube -> sky range) stayed in the wrong tone and showed as lines in the opened area. 336: in a pixel
        // that is fully sky by the exact depth, from sky samples only (the wide filter also gathered the colour of the cube in the
        // neighbouring internal pixel)
        vec3 revealedCurrent = (exactSky && exactSingle && !inBoxSurface && wsumSky > 0.0) ? sumSky / wsumSky : currentWide;
        history = revealedCurrent;
        current = revealedCurrent;
        alpha = 1.0;
        acc = 1.0;
        flicker = 0.0;
    }
    // 349: the history of the surface under a particle is kept (native TAA's freeze under smoke): the surface's reprojected (unclipped) history
    // and state are written into the history, the particle is only shown. On a pixel that cannot be kept (a moving object, a disoccluded / left
    // place, an inconsistent history) the old path; a mark is left (8192: the flicker hold and its counter off on the next frame)
    // 358 / 362: the history's 3x3 mean from the previous-frame places of this frame's internal samples (the internal sample's scene position
    // (base + 0.5) x the internal texel - the jitter, back with its own motion). It used to be taken around the output pixel's previous place:
    // the two footprints shifted by up to half an internal pixel, the difference between them (added as the change of the light) changed like a
    // step on silhouettes and thin lines, and when firing the beam's edge and the ceiling's tile lines looked stair-stepped in those frames
    vec2 histFoot = (vec2(clamp(base, ivec2(0), inMax)) + 0.5) * u_InTexel - u_JitterUV - velocity;
    bool particleFrozen = u_ParticleFreeze == 1 && reactive && !moving && !objectVelocity && !vacated && !revealed && historyDepthOk
                          && !velAmbiguous && !movedBefore;
    // Liste 1 item 11: a light line thinner than a pixel (the Parkour menu's neon strips) covers a pixel only in part of the frames. Averaged as
    // display values it came out at 0.79 of SSAA's light, which averages in linear light; where the pixel is clearly lighter than its 3x3 the
    // accumulation does so too (0.85). Not everywhere: thin dark lines would turn paler (the jump's floor and wall lines 0.91 -> 0.88 of SSAA's depth)
    // Only while the camera moves and on still surfaces: beside a moving object (the pistol, a sliding post) the lighter background grew into it by a
    // pixel (tnis_fire_pistol_rim 0.21 -> 0.34 %), and after the camera stopped single pixels settled in larger steps (play_start_stop_flicker)
    bool lightStill = u_CameraStill == 1 || moving || objectVelocity || reactive || movedBefore || vacated;
    // (Written out: Mesa turns a mix() into one of several sums, depending on the program's other mix()es. Each of the programs made from this file rounded it in another way, and the
    // difference grew from frame to frame through the history; taau_still_same_picture)
    vec3 accumulated = settled && alpha == alphaSettle ? stillSum : max(history + (current - history) * alpha, vec3(0.0));
    float lightOver = lightStill ? 0.0 : max(RGBToYCoCg(history).x, RGBToYCoCg(current).x) - mean.x;
    if (lightOver > 0.06)
        accumulated += (MixLight(history, current, alpha) - accumulated) * smoothstep(0.06, 0.15, lightOver);
    FragColor = vec4(accumulated, floor(acc * 2.0) * 64.0 + fract(acc * 2.0) * kStateFraction + flicker * 2.0 + (outsideNow ? 1.0 : 0.0)
                                                                    + ((moving || objectNear || vacated || (reactive && !particleFrozen)) ? 8192.0 : 0.0));
    // Liste 1 item 6: a reactive pixel whose 3x3 got clearly lighter than its history shows this frame. Only shown: the history keeps its
    // weight (the flame written into the history of the pixels around the kicking pistol came back as a light rim, item 13; with it in the
    // history tnis_fire_pistol_rim went 0.27 -> 0.34 %). The reactive mask is the coverage (the texture's alpha x the opacity), but an
    // emissive transparent mesh (the muzzle flame's petals, emission 10) covers the pixel visually far beyond its alpha: with at most half of
    // this frame (feedback 0.5) the flame's second frame came out 6 levels darker than SSAA's. From the 3x3 mean (Y): a sub-pixel gap that the
    // jittered samples hit or miss moves it by a third of the gap's contrast (~0.06 for the cube gaps), below the ramp's start; only a lighter
    // image (new light) counts, a darker one (dense smoke) keeps the weight as before
    float alphaShown = reactive ? max(alpha, smoothstep(0.05, 0.125, mean.x - RGBToYCoCg(historyBeforeClamp).x)) : alpha;
    DisplayOut = alphaShown > alpha ? vec4(max(mix(history, current, alphaShown), vec3(0.0)), FragColor.a) : FragColor;
    // 338: a short light change like a muzzle flash (the engine reports that a point / spot light's power changed; at most 6 frames) is not
    // written into the history (as in native TAA). The flash frame used to go into the history and, while still, fade in 0.5 seconds with
    // the accumulation's 1/18 weight: when firing the ceiling stayed +14 levels lighter, and the thin tile lines turned into white dashes
    // (on a textured surface the 3x3 box cannot clip this difference). The history from before the light (unclipped, reprojected) and its
    // state are written into the history; shown: the history + the light's low-frequency contribution (this frame's 3x3 mean - the
    // history's mean over the same footprint: the detail from the history, the light from this frame). A moving object, a pixel an object
    // left / a disocclusion, particles and an inconsistent history take the old path
    // Liste 1 item 13: not where the previous frame's history came from a moving / reactive path (the 8192 mark, as for the particle freeze):
    // after a shot the muzzle flame was written into the history of the pixels around the kicking pistol (the moving-object way), and in the
    // next light-frozen frames that history was kept and shown unclamped: a light, dotted rim around the pistol for two frames (TAA + NIS 183
    // levels against SSAA's 88)
    bool lightFrozen = u_LightingFreeze == 1 && !moving && !objectVelocity && !reactive && !vacated && !revealed && historyDepthOk && !velAmbiguous
                       && !movedBefore;
    if (particleFrozen)
    {
        // Shown: the history + the smoke's low-frequency contribution (this frame's 3x3 mean - the history's mean over the same
        // footprint): the breaks of the jittered frame do not show under faint smoke; in a dense smoke / spark core and in the flash
        // frame this frame
        // 398: the smoke's contribution from the 5x5 internal samples and the history at their places: in a 3x3 a sub-pixel gap that
        // this frame's jittered samples hit or missed moved the difference by a third of the gap's contrast from frame to frame, and the
        // gaps between the cubes blinked under the smoke (the smoke itself is soft; a 5x5 mean keeps it)
        vec3 histMean = vec3(0.0), curMean5 = vec3(0.0);
        for (int y = -2; y <= 2 * cqLoopOne; ++y)
            for (int x = -2; x <= 2 * cqLoopOne; ++x)
            {
                histMean += RGBToYCoCg(max(texture(u_History, histFoot + vec2(x, y) * u_InTexel).rgb, vec3(0.0)) / SunBefore());
                curMean5 += RGBToYCoCg(InputAt(clamp(base + ivec2(x, y), ivec2(0), inMax)));
            }
        histMean /= 25.0;
        curMean5 /= 25.0;
        // In the flash frame too (398): the raw frame there cut the gaps for that frame; the flame and sparks are shown as they are
        // Liste 1 item 6: by the coverage alone (the reactive mask) the muzzle flame's petals (emissive transparent meshes, their texture's
        // alpha soft) mostly took the smoke's way in their first frame: the history + the 5x5 low-frequency difference, the flame pale and
        // spread (TAA + NIS 14 levels darker than SSAA in the flame, 34 % of its edge pixels more than 32 levels off, native TAA 9 %). This
        // frame also where the 5x5 mean got clearly lighter than the history's (a faint smoke stays far below the ramp's start)
        float showCurrent = max(smoothstep(0.3, 0.8, reactiveNow), smoothstep(0.05, 0.125, curMean5.x - histMean.x));
        vec3 shown = mix(RGBToYCoCg(historyBeforeClamp) + curMean5 - histMean, RGBToYCoCg(currentWide), showCurrent);
        DisplayOut = vec4(max(YCoCgToRGB(shown), vec3(0.0)), FragColor.a);
        FragColor = vec4(max(historyBeforeClamp, vec3(0.0)), stateBefore);
    }
    else if (lightFrozen)
    {
        vec3 histMean = vec3(0.0);
        for (int y = -1; y <= 1 * cqLoopOne; ++y)
            for (int x = -1; x <= 1 * cqLoopOne; ++x)
                histMean += RGBToYCoCg(max(texture(u_History, histFoot + vec2(x, y) * u_InTexel).rgb, vec3(0.0)) / SunBefore());
        histMean /= 9.0;
        DisplayOut = vec4(max(YCoCgToRGB(RGBToYCoCg(historyBeforeClamp) + mean - histMean), vec3(0.0)), FragColor.a);
        FragColor = vec4(max(historyBeforeClamp, vec3(0.0)), stateBefore);
    }
    ShadowOut = (u_ShadowBoxCount > 0 && u_HasShadowFactor == 1) ? shadowNow + 2.0 : 0.0;
    if (u_HasSunNow == 1 && g_Sun)
    {
        FragColor.rgb *= SunNow();
        DisplayOut.rgb *= SunNow();
    }
    if (u_Debug == 1)
    {
        // Pink: where an object left, orange: an opened area, gold: light changing in a moving shadow, red: a moving object / the
        // reactive mask, dark red: object velocity, light green: flicker hold, green: the camera is still, purple: a young pixel,
        // blue: slow and trusted (the wide box), magenta: a sky neighbour, yellow: normal clipping (bright: the history was clipped,
        // dark: not clipped)
        vec3 tint;
        bool clamped = distance(RGBToYCoCg(historyBeforeClamp), RGBToYCoCg(history)) > 0.02;
        if (g_Sun) tint = vec3(0.1, 0.5, 0.5);   // teal: a moving shadow put on the lit surface anew
        else if (exactFromHistory) tint = vec3(1.0, 1.0, 1.0);   // white: a surface was not sampled this frame, its colour from its own history (334)
        else if (lightFrozen) tint = vec3(0.75, 0.45, 1.0);   // lilac: a pixel whose history is kept during a light change
        else if (particleFrozen) tint = vec3(1.0, 0.55, 0.9);   // pink: a pixel whose history is kept under a particle
        else if (vacated) tint = vec3(1.0, 0.4, 0.6);
        else if (revealed) tint = vec3(1.0, 0.5, 0.0);
        else if (shadowChanged) tint = vec3(1.0, 0.8, 0.0);
        else if (movingStrict || reactive) tint = vec3(1.0, 0.0, 0.0);
        else if (objectVelocity) tint = vec3(0.5, 0.0, 0.0);
        else if (velAmbiguous) tint = vec3(0.0, 1.0, 1.0) * (clamped ? 1.0 : 0.55);   // cyan: an edge with ambiguous parallax
        else if (hold) tint = vec3(0.5, 1.0, 0.6);
        else if (settle) tint = vec3(0.0, 1.0, 0.0) * (clamped ? 1.0 : 0.6);
        else if (young) tint = vec3(0.6, 0.2, 1.0);
        else if (slowTrust > 0.5) tint = vec3(0.1, 0.3, 1.0) * (clamped ? 1.0 : 0.55);
        else if (skyNear) tint = vec3(1.0, 0.0, 1.0) * (clamped ? 1.0 : 0.55);
        else tint = vec3(1.0, 1.0, 0.0) * (clamped ? 1.0 : 0.55);
        float l = clamp(dot(FragColor.rgb, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
        DebugOut = vec4(mix(vec3(l), tint, 0.65), 1.0);
    }
}
#endif

#ifdef CQ_TAAU_QUIET
#define CQ_TAAU_BY_REGIONS 1   // TAAUMove.cqsh, TAAUPlain.cqsh, TAAUStill.cqsh, TAAUStillPlain.cqsh: drawn with Include/TAARegionVertex.glsl
#include "Include/TAARegionBits.glsl"
#endif

void main()
{
#ifdef CQ_TAAU_BY_REGIONS
    if (CQ_OtherRegion())
        discard;
    else
#endif
        ResolveTAAU();
}
