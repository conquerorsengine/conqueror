#include "Include/SceneDepth.glsl"
// Included by TAAFragment.glsl (CQ_TAA_STILL_SHORT: TAAStillPlain.cqsh). What ResolveTAA comes to where the camera stands still, no light changes and nothing
// of a moving object is in reach (the regions TAARegions.cqsh leaves unmarked): the history lies at the pixel itself, nothing slid, opened up or came
// closer. The same decisions with the same limits, edges against the sky included: whoever changes the one changes the other (test taa_regions_same_image).
// The thirteen depths come in four gathers and one read; what only a few pixels need (the box of the nine colours, the wide filter) is read again there
#define CQ_STILL_TAP(across, up, k) { \
    vec3 raw = max(texelFetch(u_Current, clamp(pix + ivec2(across, up), ivec2(0), last), 0).rgb, vec3(0.0)); \
    float light = Luminance(raw); \
    raw = RGBToYCoCg(raw * (1.0 / (1.0 + light))); \
    m1 += raw - CQ_TAA_MIDDLE; m2 += (raw - CQ_TAA_MIDDLE) * (raw - CQ_TAA_MIDDLE); narrow += raw * u_FilterW[k].y; brightest = max(brightest, light); }

// (the index apart from the loop's counter: Mesa takes the length of an array a loop runs over for its number of turns and unrolls it)
vec2 StillWeight(int k) { return u_FilterW[min(k, 8)]; }

void ResolveStill()
{
    cqLoopOne = min(textureSize(u_Depth, 0).x, 1);   // (see ResolveTAA; only the loops of the rare pixels)
    ivec2 pix = ivec2(gl_FragCoord.xy), last = textureSize(u_Current, 0) - 1;
    // The history first, while few values are in use
    ivec2 histSize = textureSize(u_History, 0);
    ivec2 hn = clamp(ivec2(floor(v_UV * vec2(histSize))), ivec2(0), histSize - 1);
    vec4 stored = texelFetch(u_History, hn, 0);
    vec4 corners = textureGather(u_History, (floor(v_UV * vec2(histSize) - 0.5) + 1.0) / vec2(histSize), 3);
    vec4 stateBefore = texelFetch(u_State, hn, 0);
    // The 3x3 depths and the four two pixels away, turned like a pinwheel: each gather holds two of a side, one of a corner and the one farther out
    // (x, y, z, w are the upper left, upper right, lower right, lower left texel)
    float centerDepth = CQ_SCENE_DEPTH(texelFetch(u_Depth, pix, 0).r);
    vec4 a = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(-1, 1)) * u_Texel, 0)), b = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(1, 2)) * u_Texel, 0));
    vec4 c = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(2, 0)) * u_Texel, 0)), d = CQ_SCENE_DEPTH(textureGather(u_Depth, vec2(pix + ivec2(0, -1)) * u_Texel, 0));
    vec4 near1 = vec4(d.xy, c.wx), near2 = vec4(a.yz, b.zw), plus = vec4(c.y, a.w, b.x, d.z);
    vec4 least = min(near1, near2), most = max(near1, near2);
    float closestDepth = min(min(min(least.x, least.y), min(least.z, least.w)), min(centerDepth, 1.0));
    float farDepth = max(max(max(most.x, most.y), max(most.z, most.w)), centerDepth);
    float coverageNow = dot(vec4(lessThan(near1, vec4(0.99999))), vec4(u_FilterW[0].y, u_FilterW[1].y, u_FilterW[2].y, u_FilterW[5].y))
                      + dot(vec4(lessThan(near2, vec4(0.99999))), vec4(u_FilterW[6].y, u_FilterW[3].y, u_FilterW[8].y, u_FilterW[7].y))
                      + (centerDepth < 0.99999 ? u_FilterW[4].y : 0.0);
    coverageNow /= max(u_FilterWSum.y, 1e-4);
    bool surface = closestDepth < 1.0;
    bool skyNear = farDepth >= 1.0 || max(max(plus.x, plus.y), max(plus.z, plus.w)) >= 1.0;
    float closestW = ViewW(closestDepth), farW = ViewW(farDepth);
    float shadowNow = 1.0;
    CQ_BRANCH if (u_HasShadowMask == 1)
        shadowNow = ShadowMean();
    // This frame's 3x3
    vec3 m1 = vec3(0.0), m2 = vec3(0.0), narrow = vec3(0.0);
    float brightest = 0.0;
    CQ_STILL_TAP(-1, -1, 0) CQ_STILL_TAP(0, -1, 1) CQ_STILL_TAP(1, -1, 2)
    CQ_STILL_TAP(-1, 0, 3) CQ_STILL_TAP(0, 0, 4) CQ_STILL_TAP(1, 0, 5)
    CQ_STILL_TAP(-1, 1, 6) CQ_STILL_TAP(0, 1, 7) CQ_STILL_TAP(1, 1, 8)
    CQ_BRANCH if (isnan(m2.x + m2.y + m2.z))
    {
        // A sample that is not a number or infinite counts as black
        m1 = vec3(0.0); m2 = vec3(0.0); narrow = vec3(0.0); brightest = 0.0;
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            vec3 lin = max(texelFetch(u_Current, clamp(pix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), last), 0).rgb, vec3(0.0)), raw = Compress(lin);
            CQ_BRANCH if (isnan(raw.r + raw.g + raw.b))
                raw = lin = vec3(0.0);
            raw = RGBToYCoCg(raw);
            m1 += raw - CQ_TAA_MIDDLE; m2 += (raw - CQ_TAA_MIDDLE) * (raw - CQ_TAA_MIDDLE); narrow += raw * StillWeight(k).y; brightest = max(brightest, Luminance(lin));
        }
    }
    vec3 mean = m1 / 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3(0.0)));
    mean += CQ_TAA_MIDDLE;
    vec3 current = narrow / max(u_FilterWSum.y, 1e-4);
    // The history there
    float storedW = abs(stored.a), depthOff = abs(storedW - closestW), tol = 0.03 * closestW + 0.02;
    bool movedBefore = min(min(corners.x, corners.y), min(corners.z, corners.w)) < 0.0;
    float motionShareBefore = stateBefore.x >= 2.0 ? stateBefore.x - 2.0 : max(stateBefore.x, 0.0);
    bool moved = movedBefore && !(VelocityInFrame() && motionShareBefore < 0.001);
    bool sameSurface = surface && depthOff < tol && !moved;
    bool disoccluded = movedBefore && surface && farDepth < 1.0 && depthOff > 0.06 * closestW + 0.04 && farW < closestW * 1.05 + 0.05;
    bool skyRevealed = false;
    CQ_BRANCH if (!surface && storedW > 0.0 && storedW < 0.5 * closestW)
    {
        int surfaces = 0;
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            float w = abs(texelFetch(u_History, clamp(hn + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), histSize - 1), 0).a);
            surfaces += w > 0.0 && w < 0.5 * closestW ? 1 : 0;
        }
        skyRevealed = surfaces == 9;
    }
    vec3 rawHistory = RGBToYCoCg(Compress(max(stored.rgb, vec3(0.0))));
    float ageBefore = floor(max(stateBefore.y, 0.0) * 0.5 + 1e-3);
    float shadowBefore = stateBefore.y - 2.0 * ageBefore;
    float blurBefore = floor(stateBefore.w * 0.5 + 1e-3);
    float meanBefore = stateBefore.w - 2.0 * blurBefore;
    float zHi = floor(max(stateBefore.z, 0.0) / 32.0 + 1e-3);
    float stillBefore = max(stateBefore.z, 0.0) - 32.0 * zHi;
    float flickerBefore = floor(zHi * 0.5 + 1e-3);
    bool outsideBefore = zHi - 2.0 * flickerBefore > 0.5;
    float trust = surface && !moved ? 1.0 - smoothstep(tol, 2.0 * tol, depthOff) : 0.0;
    float stillAge = moved ? 0.0 : min(stillBefore + 1.0, 31.0);
    float blurAge = stillAge >= 18.0 ? 0.0 : blurBefore;
    bool restart = stillAge >= 3.0 && blurAge > 0.0;
    float meanOff = abs(mean.x - meanBefore);
    bool settled = stillAge >= 8.0 && meanOff < 0.12;
    bool calm = trust > 0.9 && meanOff < 0.08;
    bool silhouetteSlow = skyNear && surface && !settled && !movedBefore;
    // The box the history is clipped to
    vec3 center = mean, extent = max(sigma * (moved ? 1.25 : mix(2.5, 4.0, trust)), vec3(1e-5));
    vec3 nmin = vec3(1e9), nmax = vec3(-1e9);
    CQ_BRANCH if (moved || silhouetteSlow)
    {
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
        {
            vec3 s = SampleYCoCg(k);
            nmin = min(nmin, s);
            nmax = max(nmax, s);
        }
        CQ_BRANCH if (moved)
        {
            vec3 lo = max(mean - sigma * 1.25, nmin), hi = min(mean + sigma * 1.25, nmax);
            center = 0.5 * (hi + lo);
            extent = max(0.5 * (hi - lo), vec3(1e-5));
        }
    }
    vec3 offset = rawHistory - center;
    vec3 history = clamp(rawHistory, center - extent, center + extent);
    bool clipped = any(greaterThan(abs(offset), extent));
    CQ_BRANCH if (clipped && any(lessThan(YCoCgToRGB(history), vec3(-1e-4))))
    {
        // (against the wide filter's colour)
        vec3 wideSum = vec3(0.0);
        CQ_LOOP for (int k = 0; k < 9 * cqLoopOne; ++k)
            wideSum += SampleYCoCg(k) * StillWeight(k).x;
        vec3 clo = center - extent, chi = center + extent, way = wideSum / max(u_FilterWSum.x, 1e-4) - rawHistory;
        vec3 t = mix(vec3(0.0), (clo - rawHistory) / max(way, vec3(1e-6)), lessThan(rawHistory, clo));
        t = mix(t, (chi - rawHistory) / min(way, vec3(-1e-6)), greaterThan(rawHistory, chi));
        history = rawHistory + clamp(max(max(t.x, t.y), max(t.z, 0.0)), 0.0, 1.0) * way;
    }
    if (sameSurface)
        history = clamp(rawHistory, history - vec3(0.2, 0.015, 0.015), history + vec3(0.04, 0.015, 0.015));
    if ((settled || calm) && !movedBefore)
        history = clamp(rawHistory, center - extent - vec3(0.04, 0.02, 0.02), center + extent + vec3(0.04, 0.02, 0.02));
    // What came and went before (a thin line the jitter hits only in some frames) keeps its history
    bool outsideNow = any(greaterThan(abs(offset) - extent, vec3(0.01)));
    bool historyValid = surface && farDepth < 1.0 && depthOff < tol && !movedBefore;
    float flicker = historyValid ? clamp(flickerBefore - 1.0 + (outsideNow != outsideBefore ? 6.0 : 0.0), 0.0, 16.0) : 0.0;
    bool hold = historyValid && (flicker >= 8.0 || (flicker >= 4.0 && rawHistory.x > center.x + extent.x && u_LightingSince > 30)) && !restart;
    if (hold)
        history = rawHistory;
    CQ_BRANCH if (silhouetteSlow)
    {
        WidenBox(nmin, nmax);
        history = clamp(rawHistory, nmin, nmax);
    }
    bool shadowStanding = u_HasShadowMask == 1 && centerDepth < 1.0 && !movedBefore && depthOff < tol && farW < closestW * 1.2 + 0.05;
    if (shadowStanding && shadowBefore < 0.95 && shadowNow > shadowBefore + 0.06 && rawHistory.x < history.x)
        history = rawHistory;
    float meanOut = (stillAge > 0.0 || trust > 0.5) ? mix(meanBefore, mean.x, 0.25) : mean.x;
    // How much of it stays
    float feedback = clamp(u_Feedback, 0.5, 0.97);
    if (!moved)
        feedback = stillAge >= 31.0 ? (settled ? 0.985 : 0.96) : min(1.0 - 1.0 / (stillAge + 2.0), settled ? 0.985 : 0.96);
    if (calm)
        feedback = max(feedback, 0.98);
    if (hold)
        feedback = max(feedback, 0.96);
    if (silhouetteSlow)
        feedback = 0.98;
    if (restart)
    {
        history = rawHistory;
        feedback = max((stillAge - 2.0) / (stillAge - 1.0), 0.85);
    }
    if (disoccluded)
        feedback = min(feedback, 0.6);
    if (skyRevealed)
        feedback = 0.0;
    if (ageBefore < 16.0)
        feedback = min(feedback, u_Variant == 1 && ageBefore >= 2.0 ? 1.0 : ageBefore / (ageBefore + 1.0));
    float ageNow = movedBefore ? 1.0 : min(ageBefore + 1.0, 16.0);
    if ((u_Variant == 1 || u_Variant == 2) && hold)
    {
        history = rawHistory;
        feedback = max(feedback, u_Variant == 2 ? 0.96 : 0.9);
    }
    vec4 before = vec4(0.0);
    CQ_BRANCH if (u_HasCoverageHistory == 1)
        before = texture(u_CoverageHistory, v_UV);
    if (restart && surface && !movedBefore && before.a > 0.5 && before.g < 0.5)
        feedback = max(feedback, 0.95);
    vec3 result = mix(current, history, feedback);
    CoverageOut = vec4(coverageNow, 0.0, 0.0, 0.0);
    CQ_BRANCH if (u_HasCoverageHistory == 1)
    {
        CoverageOut.r = mix(coverageNow, before.r, feedback);
        // The record of a gap thinner than a pixel (ResolveGap) stays as the motion left it, as in ResolveTAA
        if (surface && !movedBefore && before.a > 0.5 && before.g < 0.5)
            CoverageOut.ba = before.ba;
    }
    float shadowKept = shadowNow;
    if (shadowStanding && !disoccluded)
        shadowKept = shadowNow > shadowBefore ? min(shadowNow, max(mix(shadowBefore, shadowNow, 0.25), shadowBefore + 0.05)) : mix(shadowBefore, shadowNow, 0.25);
    StateOut = vec4((ageNow <= 2.0 || movedBefore) ? 2.0 : 0.0, min(shadowKept, 0.99) + 2.0 * ageNow, stillAge + 32.0 * (2.0 * flicker + (outsideNow ? 1.0 : 0.0)),
                    clamp(meanOut, 0.0, 0.999) + 2.0 * blurAge);
    // Not brighter than the brightest of the pixels it was made from
    vec3 outRGB = max(YCoCgToRGB(result), vec3(0.0));
    float capL = min(max(brightest / (1.0 + brightest), Luminance(max(YCoCgToRGB(rawHistory), vec3(0.0)))), 0.995);
    float outL = Luminance(outRGB);
    if (outL > capL)
        outRGB *= capL / max(outL, 1e-6);
    FragColor = vec4(Expand(outRGB), closestW);
    DisplayOut = WithTranslucency(FragColor);
}
