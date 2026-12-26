// The final pass: a copy (+ an optional contrast-adaptive sharpening, like AMD CAS); included after "#version".
// CQ_SHARPEN_PLAIN (SharpenPlain.cqsh): without the parts for an image that a temporal upscaler and a spatial sharpener made (u_HasUnsharpened,
// u_HasMotionState 3). The same picture where they are off; the whole program is twice as long, and the final pass of an Intel HD 620 took 2.3 ms with it
// instead of 1.6 (Liste 4 item 2)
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
uniform sampler2D u_EdgeMask;     // EdgeMask.cqsh: the geometric edge (0..1), accumulated over time while the camera is still
uniform float u_EdgeAmount = 0.0; // the sharpness of the unsharpened image at the edges (native TAA's TAA Sharpness)
// Liste 1 item 7: the most the spatial sharpener (NIS / FSR 1 / CAS) may change a channel of TAAU's output. It has no limit of its own on
// a two-pixel wide line: the ceiling's grid lines under the bridge were 13 levels darker than SSAA (without the sharpener equal), and its choice
// of the edge direction flips with a one-level change of the input: single floor pixels jumped by 12 levels with the camera still. Twice as much
// while the camera moves slowly: the resampled history's lines are soft (with the same limit the target board's rings drifted from SSAA while climbing
// the ramp: ramp_board_frame_tnis 20.6 -> 22.4 % of its pixels, with twice the limit 20.1 %)
const float kSharpenerLimit = 0.03;
// The share of the sharpener's change on weak detail (a change below 0.008-0.02), set for each sharpener (PostProcess.cpp SharpenerShare). x: NIS 1.15,
// the floor's texture detail with a local contrast below 10 levels was at 81 % of SSAA's. y: of a pixel whose history was resampled this frame
// while the camera moves slowly (u_SlowMove 1; a fast turn 0: there most of the picture is new and already as sharp as SSAA): NIS 1.85, walking,
// the walls had 87 % of SSAA's detail, still 96 %. Not within three pixels of the sky: the wall tops' single dark pixels against it grew
// (strafe_edge_sky_dots_nis)
uniform vec2 u_SharpenerShare = vec2(1.0, 1.0);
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
uniform int u_SkyMode = 0;        // sky > 1e29), 2 the scene depth (native TAA, the same resolution as the output; sky 1.0), 0 none

#ifndef CQ_SHARPEN_PLAIN
// Sharpening perpendicular to the edge: with two neighbours along the brightness gradient (with the CAS weight). No samples are
// taken along the edge: the step pattern left from the internal resolution (the brightness changing along the edge) is not
// amplified, only the difference between the two sides of the edge grows
vec3 SharpenAcross(sampler2D tex, float amount)
{
    vec3 c = texture(tex, v_UV).rgb;
    if (amount <= 0.0)
        return c;
    vec2 t = u_InverseScreenSize;
    const vec3 lw = vec3(0.2126, 0.7152, 0.0722);
    float l[9];
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            l[(y + 1) * 3 + (x + 1)] = dot(texture(tex, v_UV + vec2(x, y) * t).rgb, lw);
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
#endif

// Is this pixel only sky (u_SkyMode)
bool IsSky(ivec2 p)
{
    float r = texelFetch(u_SkyRange, p, 0).r;
    return u_SkyMode == 1 ? r > 1e29 : r >= 1.0;
}

#ifndef CQ_SHARPEN_PLAIN
// Is a sky pixel in the 3x3 or three pixels away (the wall tops' rows, see u_SharpenerShare). Almost nowhere: no sample of the four 5x5 areas around
// the diagonal neighbours at two pixels (u_SkyWide.y: the farthest distance), which hold all these pixels, is sky, and the 17 pixels need not be read
bool SkyNear(ivec2 p, ivec2 size)
{
    if (u_SkyMode == 0)
        return false;
    ivec2 hi = size - 1;
    bool any = u_SkyMode != 1;
    for (int k = 0; k < 4 && !any; ++k)
        any = texelFetch(u_SkyWide, clamp(p + ivec2(k % 2, k / 2) * 4 - 2, ivec2(0), hi), 0).g > 1e29;
    if (!any)
        return false;
    bool sky = false;
    for (int k = 0; k < 9 && !sky; ++k)
    {
        ivec2 d = ivec2(k % 3 - 1, k / 3 - 1);
        sky = IsSky(clamp(p + d, ivec2(0), hi)) || IsSky(clamp(p + 3 * d, ivec2(0), hi));
    }
    return sky;
}

// How much darker (0..kSharpenerLimit, brightness) the darkest pixel across a thin dark line should be: 0 beside it and on anything not darker than both
// sides
float GapDeepening(sampler2D tex, float l)
{
    vec2 t = u_InverseScreenSize;
    const vec3 lw = vec3(0.2126, 0.7152, 0.0722);
    float dip = 0.0;
    for (int k = 0; k < 2; ++k)
    {
        vec2 a = k == 0 ? vec2(t.x, 0.0) : vec2(0.0, t.y);
        float near = min(dot(textureLod(tex, v_UV + a, 0.0).rgb, lw), dot(textureLod(tex, v_UV - a, 0.0).rgb, lw));
        if (near >= l)
            dip = max(dip, min(dot(textureLod(tex, v_UV + 2.0 * a, 0.0).rgb, lw), dot(textureLod(tex, v_UV - 2.0 * a, 0.0).rgb, lw)) - l);
    }
    return min(max(dip - 0.024, 0.0) * kGapDepth, kSharpenerLimit);
}
#endif

void main()
{
    vec3 c = texture(u_ScreenTexture, v_UV).rgb;
    // 366: a pixel that, together with its surroundings, is only sky is not sharpened (neither while still nor while moving; otherwise the
    // clouds' sharpness would change when stopping and starting): there is no texture detail to recover in clouds, and the temporal method's
    // slight column-by-column ripple was amplified into a vertical comb pattern in the sky uncovered by the pyramid while running sideways
    // (the user's 32 and 34). If the spatial sharpener (NIS) ran, the sky comes from the TAAU output before it
    ivec2 skySize = ivec2(0), skyPix = ivec2(0);
    if (u_SkyMode != 0)
    {
        skySize = textureSize(u_SkyRange, 0);
        skyPix = clamp(ivec2(v_UV * vec2(skySize)), ivec2(0), skySize - 1);
        bool skyOnly = IsSky(skyPix);
        for (int k = 0; k < 9 && skyOnly; ++k)
            skyOnly = IsSky(clamp(skyPix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), skySize - 1));
        if (skyOnly)
        {
#ifndef CQ_SHARPEN_PLAIN
            if (u_HasUnsharpened == 1)
                c = texture(u_Unsharpened, v_UV).rgb;
#endif
            FragColor = vec4(c, 1.0);
            return;
        }
    }
#ifndef CQ_SHARPEN_PLAIN
    if (u_HasUnsharpened == 1)
    {
        // The history's accumulated weight (its alpha, see mode 3 below): 4 on a pixel resampled this frame. Read only while the camera moves slowly
        float weight = 0.0;
        if (u_SlowMove > 0.0)
            weight = floor(mod(max(texelFetch(u_MotionState, ivec2(gl_FragCoord.xy), 0).a, 0.0), 4096.0) / 64.0 + 1e-3) * 0.5;
        vec3 plain = texture(u_Unsharpened, v_UV).rgb;
        vec3 change = c - plain;
        float weak = 1.0 - smoothstep(0.008, 0.02, max(abs(change.r), max(abs(change.g), abs(change.b))));
        // 1: the history was resampled this frame while the camera moves slowly, away from the sky (see the constants)
        bool slow = weight > 3.75 && weight < 4.25;
        vec2 em = texture(u_EdgeMask, v_UV).rg;
        bool skyNear = (slow || em.r > 0.0) && SkyNear(skyPix, skySize);
        float soft = slow && !skyNear ? u_SlowMove : 0.0;
        float share = mix(1.0, mix(u_SharpenerShare.x, u_SharpenerShare.y, soft), weak);
        float limit = mix(kSharpenerLimit, 2.0 * kSharpenerLimit, soft);
        c = clamp(plain + clamp(change * share, vec3(-limit), vec3(limit)), vec3(0.0), vec3(1.0));
        // On a geometric edge TAAU's own output instead of the spatial sharpener (NIS / FSR 1 / CAS) (330 / 314: NIS put stairs on
        // silhouettes). At a normal crease and in a thin gap (g: where the cubes meet) it is sharpened perpendicular to the edge as much
        // as in native TAA (TAA Sharpness) (286: without any sharpening the gap between distant cubes stayed paler than with native
        // TAA); a depth silhouette is not sharpened
        if (em.r > 0.0)
        {
            vec3 u = (em.g > 0.0 && u_EdgeAmount > 0.0) ? SharpenAcross(u_Unsharpened, u_EdgeAmount * em.g) : texture(u_Unsharpened, v_UV).rgb;
            float l = dot(plain, vec3(0.2126, 0.7152, 0.0722));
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
        amount += u_MotionAmount * (1.0 - clamp(stillAge / 8.0, 0.0, 1.0));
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
        float stateRaw = max(texelFetch(u_MotionState, ivec2(gl_FragCoord.xy), 0).a, 0.0);
        float acc = floor(mod(stateRaw, 4096.0) / 64.0 + 1e-3) * 0.5;
        amount += u_MotionAmount * smoothstep(1.5, 4.0, acc);
    }
#endif
    if (amount <= 0.0 || u_WeightScale <= 0.0)
    {
        FragColor = vec4(c, 1.0);
        return;
    }
    vec2 t = u_InverseScreenSize;
    vec3 n = texture(u_ScreenTexture, v_UV + vec2(0.0, t.y)).rgb;
    vec3 s = texture(u_ScreenTexture, v_UV - vec2(0.0, t.y)).rgb;
    vec3 e = texture(u_ScreenTexture, v_UV + vec2(t.x, 0.0)).rgb;
    vec3 w = texture(u_ScreenTexture, v_UV - vec2(t.x, 0.0)).rgb;
    vec3 mn = min(c, min(min(n, s), min(e, w)));
    vec3 mx = max(c, max(max(n, s), max(e, w)));
    vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0);
    amp = sqrt(amp);
    // No sharpening on a hard geometric edge (wall top / sky, an object silhouette: local contrast above 0.35): it re-stepped the
    // edge TAA had softened and made it look "spiky" from 5-6 metres. Thin detail with medium contrast (a distant step line, the gap
    // between the cubes: 0.1-0.25) is sharpened; it used to be cut from 0.06 on, so distant detail stayed soft
    float lumRange = dot(mx - mn, vec3(0.2126, 0.7152, 0.0722));
    float edgeFade = 1.0 - smoothstep(0.15, 0.35, lumRange);
    vec3 wgt = -amp * mix(0.125, 0.2, clamp(amount, 0.0, 1.0)) * edgeFade * u_WeightScale;
    vec3 result = (c + (n + s + e + w) * wgt) / (1.0 + 4.0 * wgt);
    // No halo: the result stays within the neighbourhood's range. On a sharp edge (wall top / sky) the negative weights
    // produced a dark line on one side of the edge and a bright line on the other; while the camera moved this line made the
    // edge look stair-stepped
    FragColor = vec4(clamp(result, mn, mx), 1.0);
}
