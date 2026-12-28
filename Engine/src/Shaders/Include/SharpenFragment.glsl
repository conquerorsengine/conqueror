#include "Include/SceneDepth.glsl"
// The final pass: a copy (+ an optional contrast-adaptive sharpening, like AMD CAS); included after "#version".
// CQ_SHARPEN_PLAIN (SharpenPlain.cqsh): without the parts for an image that a temporal upscaler and a spatial sharpener made (u_HasUnsharpened,
// u_HasMotionState 3). The same picture where they are off; the whole program is twice as long, and the final pass of an Intel HD 620 took 2.3 ms with it
// instead of 1.6 (Liste 4 item 2)
#include "Include/GatherCompat.glsl"
#include "Include/HistoryGrowth.glsl"
layout(location = 0) out vec4 FragColor;
in vec2 v_UV;
uniform sampler2D u_ScreenTexture;
uniform vec2 u_InverseScreenSize;
uniform float u_Amount = 0.0;
// TAA state (z: the still age 0..31 + 32 x the flicker info): while the camera moves the history is resampled every frame with a
// sub-pixel shift and softens; the sharpness increases while moving and in the first frames after stopping (until the
// re-accumulation sharpens it)
uniform sampler2D u_MotionState;
uniform int u_HasMotionState = 0;
uniform float u_MotionAmount = 0.0;
// 341: the multiplier of the kernel weight (1: unchanged). The amount chooses the weight between 0.125 and 0.2; a fade going to zero
// dropped from the full weight to zero on the last frame, the multiplier brings it down to zero continuously
uniform float u_WeightScale = 1.0;
#ifndef CQ_SHARPEN_PLAIN
// 330: TAA + NIS / FSR 1 / CAS (a spatial sharpener after TAAU): on a geometric edge (a depth discontinuity or a normal crease in the
// 3x3 at the internal resolution) TAAU's unsharpened output instead of the sharpener's output. The sub-pixel steps on TAAU's edges (as
// small as native TAA's: on average 0.14 pixels from a straight line on the ramp's edge) grew to 0.20 with sharpening and the edges
// looked stair-stepped; the texture detail (everywhere that is not an edge) stays sharpened
uniform sampler2D u_Unsharpened;
uniform int u_HasUnsharpened = 0;
uniform int u_StateInAlpha = 0;   // 1: TAAU's output (u_Unsharpened, without a spatial sharpener u_ScreenTexture) comes straight from FXAA.cqsh mode 2
uniform sampler2D u_EdgeMask;     // EdgeMask.cqsh: the geometric edge (0..1), accumulated over time while the camera is still
uniform float u_EdgeAmount = 0.0; // the sharpness of the unsharpened image at the edges (native TAA's TAA Sharpness)
// Liste 1 item 7: the most the spatial sharpener (NIS / FSR 1 / CAS) may change a channel of TAAU's output. It has no limit of its own on
// a two-pixel wide line: the ceiling's grid lines under the bridge were 13 levels darker than SSAA (without the sharpener equal), and its choice
// of the edge direction flips with a one-level change of the input: single floor pixels jumped by 12 levels with the camera still. Twice as much
// while the camera moves slowly: the resampled history's lines are soft (with the same limit the target board's rings drifted from SSAA while climbing
// the ramp: ramp_board_frame_tnis 20.6 -> 22.4 % of its pixels, with twice the limit 20.1 %)
const float kSharpenerLimit = 0.03;
// The most the spatial sharpener and the motion sharpness after it may darken a channel together (see the end)
const float kDarkerLimit = 0.07;
// The share of the sharpener's change on weak detail (a change below 0.008-0.02), set for each sharpener (PostProcess.cpp SharpenerShare). x: NIS 1.15,
// the floor's texture detail with a local contrast below 10 levels was at 81 % of SSAA's. y: of a pixel whose history was resampled this frame
// while the camera moves slowly (u_SlowMove 1; a fast turn 0: there most of the picture is new and already as sharp as SSAA): NIS 1.85, walking,
// the walls had 87 % of SSAA's detail, still 96 %. Not within three pixels of the sky: the wall tops' single dark pixels against it grew
// (strafe_edge_sky_dots_nis)
uniform vec3 u_SharpenerShare = vec3(1.0);   // z: the share of the whole change on a pixel not made of raw samples
// The same on a pixel made of raw samples: x the surface keeps its size on the screen, y it grows by 4 % a frame or more; z: as x, of a change that makes the pixel lighter; w: how much of
// weak detail's change goes there
uniform vec4 u_RawShare = vec4(1.0, 1.0, 1.0, 0.0);
uniform float u_SettledShare = 1.0;          // the same on a pixel that has gathered the whole jitter cycle: its samples have the weights of SSAA's and leave little to make up for
uniform float u_UpscalerAmount = 0.0;        // the part of u_Amount that makes up for TAAU's softness (TAAU and TSR, no spatial sharpener): the same shares of it stay
// A dark line between two geometric edges (the gaps between the pyramid's cubes) is one or two internal pixels wide: its darkest pixel stayed 8
// levels lighter than SSAA's (25 / 17 while aiming) and SharpenAcross cannot help, its result stays within the neighbours' range. The darkest pixel
// across it goes deeper by this share of its depth against the pixels two to the side, at most by kSharpenerLimit (0.2 made the gaps darker than SSAA's from
// 11 m, aim_fire_gaps 0.96 -> 1.08). Not beside the sky (the wall tops stayed straighter without it)
const float kGapDepth = 0.06;
uniform float u_SlowMove = 0.0;
#endif
uniform sampler2D u_SkyRange;     // 366: the sky mask: 1 the exact depth range at TAAU's output resolution (x the nearest view distance,
#ifndef CQ_SHARPEN_PLAIN
uniform sampler2D u_SkyWide;      // u_SkyMode 1: the nearest / farthest view distance of the 5x5 pixels around each pixel (ExactDepth::WideTexture)
#endif
uniform vec2 u_ProjZ = vec2(0.0, 1.0);    // with u_SkyMode 2 and a growth: distance = y / (z_ndc + x)
uniform int u_RawFrames = 0;               // 1: TAAU made pixels of the raw samples of the last frames, 2: only those of moving objects (the camera stands)
uniform vec2 u_Growth = vec2(0.0, 1.0);   // with u_SkyMode: how far the camera came forward since the previous frame, its focal length / the previous one
uniform int u_SkyMode = 0;        // sky > 1e29), 2 the scene depth (native TAA, the same resolution as the output; sky 1.0), 0 none

// The pixel d away from this one: unfiltered (this pass runs at the picture's own size, so every read is a pixel's middle; a filtered read of a 16-bit float texture costs two)
ivec2 g_Pixel, g_Last;
vec3 At(sampler2D tex, ivec2 d) { return texelFetch(tex, clamp(g_Pixel + d, ivec2(0), g_Last), 0).rgb; }

#ifndef CQ_SHARPEN_PLAIN
// Sharpening perpendicular to the edge: with two neighbours along the brightness gradient (with the CAS weight). No samples are
// taken along the edge: the step pattern left from the internal resolution (the brightness changing along the edge) is not
// amplified, only the difference between the two sides of the edge grows
vec3 SharpenAcross(sampler2D tex, float amount)
{
    vec3 c = At(tex, ivec2(0));
    if (amount <= 0.0)
        return c;
    vec2 t = u_InverseScreenSize;
    const vec3 lw = vec3(0.2126, 0.7152, 0.0722);
    float l[9];
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            l[(y + 1) * 3 + (x + 1)] = dot(At(tex, ivec2(x, y)), lw);
    vec2 g = vec2((l[2] + 2.0 * l[5] + l[8]) - (l[0] + 2.0 * l[3] + l[6]), (l[6] + 2.0 * l[7] + l[8]) - (l[0] + 2.0 * l[1] + l[2]));
    float gl = length(g);
    if (gl < 1e-4)
        return c;
    vec2 n = g / gl;
    vec3 a = texture(tex, v_UV + n * t).rgb;
    vec3 b = texture(tex, v_UV - n * t).rgb;
    vec3 mn = min(c, min(a, b));
    vec3 mx = max(c, max(a, b));
    vec3 amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0));
    float edgeFade = 1.0 - smoothstep(0.15, 0.35, dot(mx - mn, lw));
    vec3 wgt = -amp * 2.0 * mix(0.125, 0.2, clamp(amount, 0.0, 1.0)) * edgeFade;
    return clamp((c + (a + b) * wgt) / (1.0 + 2.0 * wgt), mn, mx);
}

// The weight TAAU's history has gathered: from the alpha of its output (FXAA.cqsh mode 2 wrote it there) or from the history itself (16 bytes a
// pixel for one number: a third of this pass's time)
float AccumulatedWeight(float alpha)
{
    return u_StateInAlpha == 1 ? alpha : floor(mod(max(texelFetch(u_MotionState, g_Pixel, 0).a, 0.0), 8192.0) / 64.0 + 1e-3) * 0.5;
}

#endif
// Is this pixel only sky (u_SkyMode)
bool IsSkyValue(float r) { return u_SkyMode == 1 ? r > 1e29 : r >= 1.0; }
// What u_SkyRange holds: a distance (1) or the scene's depth (2)
#define CQ_SKY_VALUE(read) (u_SkyMode == 1 ? (read) : CQ_SCENE_DEPTH(read))

#ifndef CQ_SHARPEN_PLAIN
// Is a sky pixel in the 3x3 or three pixels away (the wall tops' rows, see u_SharpenerShare). Almost nowhere: no sample of the four 5x5 areas around
// the diagonal neighbours at two pixels (u_SkyWide.y: the farthest distance), which hold all these pixels, is sky, and the 17 pixels need not be read
bool SkyNear(ivec2 p, ivec2 size)
{
    if (u_SkyMode == 0)
        return false;
    ivec2 hi = size - 1;
    if (u_SkyMode == 1)
    {
        float farthest = 0.0;
        for (int k = 0; k < 4; ++k)
            farthest = max(farthest, texelFetch(u_SkyWide, clamp(p + ivec2(k % 2, k / 2) * 4 - 2, ivec2(0), hi), 0).g);
        if (farthest <= 1e29)
            return false;
    }
    float r = 0.0;   // (all reads side by side: one after the other, each behind the question whether the last one was sky, they held up the pixels around)
    for (int k = 0; k < 9; ++k)
    {
        ivec2 d = ivec2(k % 3 - 1, k / 3 - 1);
        r = max(r, max(CQ_SKY_VALUE(texelFetch(u_SkyRange, clamp(p + d, ivec2(0), hi), 0).r), CQ_SKY_VALUE(texelFetch(u_SkyRange, clamp(p + 3 * d, ivec2(0), hi), 0).r)));
    }
    return IsSkyValue(r);
}

// How much darker (0..kSharpenerLimit, brightness) the darkest pixel across a thin dark line should be: 0 beside it and on anything not darker than both
// sides
float GapDeepening(sampler2D tex, float l)
{
    const vec3 lw = vec3(0.2126, 0.7152, 0.0722);
    float dip = 0.0;
    for (int k = 0; k < 2; ++k)
    {
        ivec2 a = k == 0 ? ivec2(1, 0) : ivec2(0, 1);
        float near = min(dot(At(tex, a), lw), dot(At(tex, -a), lw)), far = min(dot(At(tex, 2 * a), lw), dot(At(tex, -2 * a), lw));
        dip = near >= l ? max(dip, far - l) : dip;
    }
    return min(max(dip - 0.024, 0.0) * kGapDepth, kSharpenerLimit);
}

#endif
// The kernel's weight for a sharpness of 0..1
float Strength(float amount)
{
    return amount > 0.0 ? mix(0.125, 0.2, min(amount, 1.0)) : 0.0;
}

#ifndef CQ_SHARPEN_PLAIN
bool OneSurface(vec2 r)
{
    return r.x > 1e29 || r.y <= r.x * 1.02 + 0.02;
}

// SSAA's weights reach over a pixel's border (Lanczos-2, Downsample.cqsh): where a silhouette runs between two pixels, each has 7.5 % of the other one's light. The raw samples are taken from the
// pixel's own surface only (RawFrames.glsl), so it is added here. A pixel with two surfaces has its share of both already (left out: a thin post turned pale, 36 levels bright became 66). Once
// the camera stands TAAU's own samples reach over the border too, but for the sky, which it keeps off (still: the sky's pixels only; elsewhere the gaps between the aimed cubes got paler)
vec3 BesideSurface(vec3 own, ivec2 pix, ivec2 size, bool moves)
{
    vec2 r = texelFetch(u_SkyRange, pix, 0).rg;
    if (!OneSurface(r) || !moves && r.x <= 1e29)
        return own;
    vec3 more = vec3(0.0);
    for (int k = 0; k < 4; ++k)
    {
        ivec2 o = k < 2 ? ivec2(k * 2 - 1, 0) : ivec2(0, k * 2 - 5);
        vec2 q = texelFetch(u_SkyRange, clamp(pix + o, ivec2(0), size - 1), 0).rg;
        if (OneSurface(q) && (!moves || r.x > q.y * 1.03 + 0.03 || q.x > r.y * 1.03 + 0.03))
        {
            vec3 c = At(u_Unsharpened, o);
            more += c * c - own * own;
        }
    }
    return sqrt(max(own * own + 0.075 * more, vec3(0.0)));
}
#endif

void main()
{
    g_Last = textureSize(u_ScreenTexture, 0) - 1;
    g_Pixel = clamp(ivec2(v_UV * vec2(g_Last + 1)), ivec2(0), g_Last);
    vec4 shown = texelFetch(u_ScreenTexture, g_Pixel, 0);
    vec3 c = shown.rgb;
#ifdef CQ_SHARPEN_PLAIN
    vec4 own = shown;
#else
    vec4 own = u_HasUnsharpened == 1 ? texelFetch(u_Unsharpened, g_Pixel, 0) : shown;   // TAAU's output without the spatial sharpener
    float edge = 0.0;
    bool raw = false;   // made of the raw samples of the last frames (ExactHist.cqsh)
    vec2 rawShare = vec2(0.0);   // the share of the sharpeners' change on such a pixel: x darker, y lighter
    float rawWeak = 1.0;         // and of weak detail's
#endif
    float kept = 1.0;   // where the picture grows little of the resampled history is kept, and what makes up for its softness is needed as little
    // 366: a pixel that, together with its surroundings, is only sky is not sharpened (neither while still nor while moving; otherwise the
    // clouds' sharpness would change when stopping and starting): there is no texture detail to recover in clouds, and the temporal method's
    // slight column-by-column ripple was amplified into a vertical comb pattern in the sky uncovered by the pyramid while running sideways
    // (the user's 32 and 34). If the spatial sharpener (NIS) ran, the sky comes from the TAAU output before it
    ivec2 skySize = ivec2(0), skyPix = ivec2(0);
    if (u_SkyMode != 0)
    {
        skySize = textureSize(u_SkyRange, 0);
        skyPix = clamp(ivec2(v_UV * vec2(skySize)), ivec2(0), skySize - 1);
        // The 3x3 by four gathers side by side (a gather's corner is the point its four texels share)
        float distance0 = texelFetch(u_SkyRange, skyPix, 0).r;
        distance0 = CQ_SKY_VALUE(distance0);
        bool skyOnly = IsSkyValue(distance0);
        if (!skyOnly)
        {
            float away = max(u_SkyMode == 1 ? distance0 : u_ProjZ.y / (distance0 * 2.0 - 1.0 + u_ProjZ.x), 1e-3);
            float growth = (away + u_Growth.x) / away * u_Growth.y - 1.0;
            kept = HistoryKept(growth, u_SkyMode == 1 ? kGrowthTAAU : kGrowthTAA);
#ifndef CQ_SHARPEN_PLAIN
            if (u_SkyMode == 1 && u_RawFrames > 0 && (u_HasUnsharpened == 1 || u_HasMotionState == 3))   // (own: TAAU's output, its alpha the weight)
            {
                // (2: the others pass that weight while they gather)
                raw = abs(AccumulatedWeight(own.a) - kRawWeight) < 0.25 && (u_RawFrames == 1 || own.a > 8191.5);
                kept = raw ? kRawKept : kept;
                float grows = smoothstep(0.0, 0.04, growth);
                rawShare = vec2(mix(u_RawShare.x, u_RawShare.y, grows), u_RawShare.z);
                rawWeak = raw ? 1.0 - u_RawShare.w * (1.0 - grows) : 1.0;
            }
#endif
        }
        if (skyOnly)
        {
            vec2 texel = 1.0 / vec2(skySize), at = vec2(skyPix) * texel;
            vec4 a = textureGather(u_SkyRange, at, 0), b = textureGather(u_SkyRange, at + vec2(texel.x, 0.0), 0);
            vec4 d = textureGather(u_SkyRange, at + vec2(0.0, texel.y), 0), e = textureGather(u_SkyRange, at + texel, 0);
            // (the smallest converted value: with the depth turned round 1 - the largest stored one)
            vec4 least = min(min(CQ_SKY_VALUE(a), CQ_SKY_VALUE(b)), min(CQ_SKY_VALUE(d), CQ_SKY_VALUE(e)));
            skyOnly = IsSkyValue(min(min(least.x, least.y), min(least.z, least.w)));
        }
        if (skyOnly)
        {
            FragColor = vec4(own.rgb, 1.0);
            return;
        }
    }
#ifndef CQ_SHARPEN_PLAIN
    if (u_HasUnsharpened == 1)
    {
        // The history's accumulated weight (its alpha, see mode 3 below): 4 on a pixel resampled this frame, up to 17.5 while the camera stands
        float weight = AccumulatedWeight(own.a);
        vec3 plain = own.rgb;
        vec2 em = texelFetch(u_EdgeMask, g_Pixel, 0).rg;
        // (a thin gap, em.g, keeps the whole change: between distant cubes it is narrower than a pixel and stays paler than SSAA's even so)
        vec3 change = c - plain;
        change *= raw ? (change.r + change.g + change.b < 0.0 ? rawShare.x : rawShare.y) : mix(u_SharpenerShare.z, u_SettledShare, smoothstep(5.0, 16.0, weight) * (1.0 - em.g));
        float weak = 1.0 - smoothstep(0.008, 0.02, max(abs(change.r), max(abs(change.g), abs(change.b))));
        // 1: the history was resampled this frame while the camera moves slowly, away from the sky (see the constants)
        bool slow = u_SlowMove > 0.0 && (raw || (weight > 3.75 && weight < 4.25));
        bool skyNear = (slow || em.r > 0.0) && SkyNear(skyPix, skySize);
        float soft = slow && !skyNear ? u_SlowMove * kept : 0.0;
        float share = mix(1.0, mix(u_SharpenerShare.x, u_SharpenerShare.y, soft) * rawWeak, weak);
        float limit = mix(kSharpenerLimit, 2.0 * kSharpenerLimit, soft);
        c = clamp(plain + clamp(change * share, vec3(-limit), vec3(limit)), vec3(0.0), vec3(1.0));
        // On a geometric edge TAAU's own output instead of the spatial sharpener (NIS / FSR 1 / CAS) (330 / 314: NIS put stairs on
        // silhouettes). At a normal crease and in a thin gap (g: where the cubes meet) it is sharpened perpendicular to the edge as much
        // as in native TAA (TAA Sharpness) (286: without any sharpening the gap between distant cubes stayed paler than with native
        // TAA); a depth silhouette is not sharpened
        edge = em.r;
        if (em.r > 0.0)
        {
            vec3 u = (em.g > 0.0 && u_EdgeAmount > 0.0) ? SharpenAcross(u_Unsharpened, u_EdgeAmount * em.g) : own.rgb;
            float l = dot(plain, vec3(0.2126, 0.7152, 0.0722));
            if (u_SkyMode == 1 && em.g < 1.0)
                u = mix(u, BesideSurface(own.rgb, skyPix, skySize, weight < 8.0), 1.0 - em.g);
            if (!skyNear)
                u *= 1.0 - GapDeepening(u_Unsharpened, l) / max(l, 0.02);
            c = mix(c, u, em.r);
        }
    }
#endif
    float amount = u_Amount;
    if (u_HasMotionState == 1 && u_MotionAmount > 0.0)
    {
        float stillAge = mod(max(texture(u_MotionState, v_UV).z, 0.0), 32.0);
        amount += u_MotionAmount * (1.0 - clamp(stillAge / 8.0, 0.0, 1.0)) * kept;
    }
    else if (u_HasMotionState == 2)
        amount += u_MotionAmount;   // over the whole image if the camera moved this frame
#ifndef CQ_SHARPEN_PLAIN
    else if (u_HasMotionState == 3)
    {
        // Liste 1 item 13: TAAU (u_MotionState = its new history: alpha 64 x (2 x the accumulated weight) + flags). The motion sharpness makes up
        // for the history's resampling softness; a young pixel (fewer than 4 samples: newly seen while turning, opened behind an object) has no
        // resampled history: it is this frame's internal samples interpolated (Catmull-Rom, TAAU.cqsh) and already as sharp as SSAA, the
        // extra sharpening only brought out the internal resolution's steps
        float acc = AccumulatedWeight(own.a);
        amount += u_MotionAmount * smoothstep(1.5, 4.0, acc) * kept;
    }
#endif
    float strength = Strength(amount);
#ifndef CQ_SHARPEN_PLAIN
    if (u_UpscalerAmount > 0.0)
        strength = mix(Strength(amount - u_UpscalerAmount), strength, raw ? rawShare.x : mix(1.0, u_SettledShare, smoothstep(5.0, 16.0, AccumulatedWeight(own.a))));
#endif
    if (strength <= 0.0 || u_WeightScale <= 0.0)
    {
        FragColor = vec4(c, 1.0);
        return;
    }
    vec3 n = At(u_ScreenTexture, ivec2(0, 1));
    vec3 s = At(u_ScreenTexture, ivec2(0, -1));
    vec3 e = At(u_ScreenTexture, ivec2(1, 0));
    vec3 w = At(u_ScreenTexture, ivec2(-1, 0));
    vec3 mn = min(c, min(min(n, s), min(e, w)));
    vec3 mx = max(c, max(max(n, s), max(e, w)));
    vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0);
    amp = sqrt(amp);
    // No sharpening on a hard geometric edge (wall top / sky, an object silhouette: local contrast above 0.35): it re-stepped the
    // edge TAA had softened and made it look "spiky" from 5-6 metres. Thin detail with medium contrast (a distant step line, the gap
    // between the cubes: 0.1-0.25) is sharpened; it used to be cut from 0.06 on, so distant detail stayed soft
    float lumRange = dot(mx - mn, vec3(0.2126, 0.7152, 0.0722));
    float edgeFade = 1.0 - smoothstep(0.15, 0.35, lumRange);
    vec3 wgt = -amp * strength * edgeFade * u_WeightScale;
    vec3 result = (c + (n + s + e + w) * wgt) / (1.0 + 4.0 * wgt);
    // No halo: the result stays within the neighbourhood's range. On a sharp edge (wall top / sky) the negative weights
    // produced a dark line on one side of the edge and a bright line on the other; while the camera moved this line made the
    // edge look stair-stepped
    result = clamp(result, mn, mx);
#ifndef CQ_SHARPEN_PLAIN
    // The motion sharpness after TAAU and a sharpener: the two together darken TAAU's output by at most kDarkerLimit. The second one drew lines the sharpener had deepened already
    // darker than SSAA's (walking backwards from the targets: SSAA 87, TAAU 82, after NIS 67, after both 61). Pixels that get lighter have no limit: beside an edge they came closer to
    // SSAA (climbing the ramp by 1.4-2.8 levels, with a limit the silhouettes were softer). On a geometric edge the spatial sharpener was undone above, this one works alone and
    // without a limit, and so does the user's own Sharpen (u_Amount). Where the picture grows the history is short and its lines are as deep as SSAA's: less is left to add (kept)
    if (u_HasUnsharpened == 1 && u_Amount <= 0.0)
        result = mix(max(result, min(c, own.rgb - kDarkerLimit * kept * kept)), result, edge);
#endif
    FragColor = vec4(result, 1.0);
}
