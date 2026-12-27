// Liste 1 items 2, 4, 7, 11: the pixels of TAA with an upscaler made of the raw samples of the last frames. ExactHist.cqsh: where nothing moves by itself; ExactHistMoves.cqsh
// (CQ_RAW_MOVES): the rest. Needs v_UV, u_Depth, u_InvViewProjNow, u_ProjZ, u_InTexel, u_OutTexel, u_JitterUV, u_ExactWide, u_MotionTiles, Include/Common.glsl, Include/Vignette.glsl
// Liste 1 items 2, 4, 11: TAAU's inputs of this frame and the last ones (RawFrame.cqsh: the colour squared and without its vignette, the distance), side by side in one texture
#include "Include/HistoryGrowth.glsl"
const int kRawFrames = 8;
uniform sampler2D u_RawFrames;
uniform int u_RawLight = 0;                // 1: the light of the scene changed in this frame
uniform int u_RawCount = 0;
uniform vec4 u_RawRows[kRawFrames * 3];   // the x, y and w row of each one's unjittered view-projection
uniform vec4 u_RawPlace[kRawFrames];      // its jitter (internal pixels), its first texel
uniform vec4 u_RawZoom[kRawFrames];       // x: the focal length now / then, y: its age in frames, z 1: u_RawVelocity has its objects' motion
#ifdef CQ_RAW_MOVES
uniform sampler2D u_RawVelocity;          // the same places: how the object of a sample moved in that frame (uv)
#endif
uniform sampler2D u_ExactShare;           // the nearest surface's share of the pixel in this frame's exact depth
uniform sampler2D u_FogDelta;             // the fog's change since the previous frame (the internal resolution)
uniform int u_HasFogDelta = 0;

// While the camera moves TAAU's history is resampled in every frame, and walking towards something also enlarged: after a few frames it has lost its fine lines (running up a ramp by 5 % a
// frame a line kept half of its depth, walking past the targets the textures 0.6 of their contrast). The raw samples of the last eight frames do not grow softer: each is put where its
// surface is now. The four around the pixel's place in every frame, those of its own surface only (32 reads; the enlarged history takes 36). In a pixel with two surfaces each one's samples come with
// its own motion, and the exact depth says how much of the pixel is the nearer one's. The result is the pixel's colour, TAAU only passes it on. Averaged in
// linear light (gamma 2.0) as SSAA averages its samples: averaged as display values the silhouettes were 4.4 levels off SSAA instead of 2.7
const float kRawKernel = -2.7;    // TAAU's for this frame's samples
const int kRawRecent = 3;         // the older frames' mean stays within the colours these see
const float kRawThere = 0.75;     // output pixels: samples this near to each other saw the same place
const float kRawLeast = 0.1;      // a surface that covers a tenth of the pixel has few samples near the pixel's middle, but its colour is known
#ifdef CQ_RAW_MOVES
bool g_Moves = false;             // a surface of the pixel moves by itself
const float kRawMoves = 0.05;     // output pixels a frame: an object that keeps its place on the screen (the weapon while the player stands) has a history nobody resamples

// Whose are the samples of the surface at this distance in this frame: 1 of something that stands still, -1 of an object that moves by itself, 0 of neither (in reach of a moving shadow, just
// uncovered). The one of the 3x3 nearest to the pixel counts. 0 too where two of them meet at this distance: at the edge of a moving
// shadow (it reaches a little further than its volume), and where an object touches the ground, the depth cannot tell whose part of the pixel is whose (the flat foot of a moving target had
// gaps, made of the ground's samples)
float RawOwner(float own, float slack, vec2 at, ivec2 last, out vec2 moved)
{
    float least = 1e9, owner = 0.0;
    float lowest = 2.0, highest = -2.0;
    ivec2 c = ivec2(floor(at)), t = c;
    for (int k = 0; k < 9; ++k)
    {
        ivec2 n = clamp(c + ivec2(k % 3, k / 3) - 1, ivec2(0), last);
        float a = texelFetch(u_RawFrames, n + ivec2(u_RawPlace[0].zw), 0).a, far = abs(a);
        if (a > 0.0 && a < 2.0 * kRawCovered)   // something transparent covers a part of the pixel: TAAUReactive.cqsh draws it
        {
            moved = vec2(0.0);
            return 0.0;
        }
        if (a == 0.0)
        {
            float z = texelFetch(u_Depth, n, 0).r;
            far = z >= 1.0 ? 6e4 : u_ProjZ.y / (z * 2.0 - 1.0 + u_ProjZ.x);
        }
        if (abs(far - own) >= slack)
            continue;
        lowest = min(lowest, sign(a));
        highest = max(highest, sign(a));
        vec2 d = vec2(n) + 0.5 - at;
        if (a != 0.0 && dot(d, d) < least)
        {
            least = dot(d, d);
            owner = sign(a);
            t = n;
        }
    }
    if (lowest != highest)
        owner = 0.0;
    moved = owner < 0.0 ? texelFetch(u_RawVelocity, t + ivec2(u_RawPlace[0].zw), 0).xy : vec2(0.0);
    return owner;
}
#endif

bool RawColor(vec2 r, bool mixed, out vec3 color)
{
    color = vec3(0.0);
    if (r.x > 1e29)
        return false;
    vec2 inSize = 1.0 / u_InTexel, ratio = u_InTexel / u_OutTexel;
    ivec2 base = ivec2(floor((v_UV + u_JitterUV) * inSize)), center = clamp(base, ivec2(0), ivec2(inSize) - 1);
#ifndef CQ_RAW_MOVES
    // An object that moves by itself or its shadow in reach: ExactHistMoves.cqsh draws the pixel afterwards
    if (u_HasMotionTiles == 1 && texelFetch(u_MotionTiles, center / 4, 0).r > 0.1)
        return false;
#endif
    vec3 nearColor = vec3(0.0), farColor = vec3(0.0);
    float vignette = u_Vignette.z > 0.0 ? VignetteAt(v_UV) : 1.0;
    float near = mixed ? r.x : 2.0 / (1.0 / r.x + 1.0 / r.y);
    for (int s = 0; s < (mixed ? 2 : 1); ++s)
    {
        float own = s == 0 ? near : r.y, other = s == 0 ? r.y : r.x;
        bool sky = own > 1e29;
        vec4 p = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, sky ? 0.999999 : u_ProjZ.y / own - u_ProjZ.x, 1.0);
        float now = 1.0 / p.w;
        p /= p.w;
        if (s == 0)
        {
            // Does the exact depth show what the scene shows here (it knows nothing of billboards and textures with holes)
            vec2 g = vec2(base) * u_InTexel, gx = vec2(u_InTexel.x, 0.0), gy = vec2(0.0, u_InTexel.y);
            vec4 a = textureGather(u_Depth, g, 0), b = textureGather(u_Depth, g + gx, 0), c = textureGather(u_Depth, g + gy, 0), d = textureGather(u_Depth, g + u_InTexel, 0);
            vec4 lo = min(min(a, b), min(c, d)), hi = max(max(a, b), max(c, d));
            float nearest = min(min(lo.x, lo.y), min(lo.z, lo.w)), farthest = max(max(hi.x, hi.y), max(hi.z, hi.w));
            vec2 wide = texelFetch(u_ExactWide, ivec2(gl_FragCoord.xy), 0).rg;
            float wNearest = u_ProjZ.y / (nearest * 2.0 - 1.0 + u_ProjZ.x), wFarthest = farthest >= 1.0 ? 1e30 : u_ProjZ.y / (farthest * 2.0 - 1.0 + u_ProjZ.x);
            if (nearest >= 1.0 || wNearest < wide.x * 0.97 - 0.02 || wFarthest > (wide.y > 1e29 ? 1e31 : wide.y * 1.03 + 0.02))
                return false;
        }
#ifdef CQ_RAW_MOVES
        float slack = 0.03 * own + 0.02 + (mixed ? 0.0 : 2.5 * (r.y - r.x));
        bool moves = false;
        if (!sky)
        {
            vec2 moved;
            float owner = RawOwner(own, slack, (v_UV + u_JitterUV) * inSize, ivec2(inSize) - 1, moved);
            if (owner == 0.0)
                return false;
            moves = owner < 0.0;
            if (moves && length(moved / u_OutTexel) < kRawMoves)
                return false;
            g_Moves = g_Moves || moves;
            if (moves)
                p.xyz = vec3(v_UV, own);   // from here on: where the object was in the frame looked at, and how far away
        }
#else
        const bool moves = false;
#endif
        vec3 sum = vec3(0.0), older = vec3(0.0), lo = vec3(1e9), hi = vec3(-1e9);
        float weight = 0.0, olderWeight = 0.0, age = 0.0, touching = 0.0;
        // Did the surface change its picture? This frame's sample nearest to the pixel (its place, its brightness) against what the older frames saw at that very place: the darkest and the lightest
        vec3 newest = vec3(0.0, 0.0, -1.0);
        vec2 there = vec2(1e9, -1e9);
        float count = 0.0;
        for (int k = 0; k < min(u_RawCount, kRawFrames); ++k)
        {
            if (moves && (u_RawZoom[k].z == 0.0 || u_RawZoom[k].y != float(k)))
                break;
            float w = moves ? p.z : dot(u_RawRows[k * 3 + 2], p);
            if (w <= 0.0)
                continue;
            vec2 uv = moves ? p.xy : vec2(dot(u_RawRows[k * 3], p), dot(u_RawRows[k * 3 + 1], p)) / w * 0.5 + 0.5;
            vec2 q = uv * inSize + u_RawPlace[k].xy - 0.5, b = floor(q), f = q - b;
            if (any(lessThan(b, vec2(0.0))) || any(greaterThan(b, inSize - 2.0)))
            {
                if (moves)
                    break;
                continue;
            }
            ivec2 t = ivec2(b + u_RawPlace[k].zw);
            // The distances to the pixel, in output pixels of now
            vec2 size = ratio * (w / now * u_RawZoom[k].x), a = -f * size, c = (1.0 - f) * size;
            vec4 dx = vec4(a.x, c.x, a.x, c.x), dy = vec4(a.y, a.y, c.y, c.y);
            vec4 wt = exp(kRawKernel * (dx * dx + dy * dy));
            dx -= newest.x;
            dy -= newest.y;
            bvec4 near4 = lessThan(dx * dx + dy * dy, vec4(kRawThere * kRawThere));
            vec4 c0 = texelFetch(u_RawFrames, t, 0), c1 = texelFetch(u_RawFrames, t + ivec2(1, 0), 0);
            vec4 c2 = texelFetch(u_RawFrames, t + ivec2(0, 1), 0), c3 = texelFetch(u_RawFrames, t + ivec2(1, 1), 0);
            vec4 far4 = vec4(c0.a, c1.a, c2.a, c3.a) * (moves ? -1.0 : 1.0), off = abs(far4 - w);
#ifdef CQ_RAW_MOVES
            // An object at this distance was seen here: thinner than a sample (that foot) this frame may have missed it
            if (!moves && !sky)
                touching += dot(wt, vec4(lessThan(abs(far4 + w), vec4(slack))));
#endif
            if (sky)
                wt *= vec4(greaterThan(far4, vec4(5e4)));
            else
                wt *= vec4(lessThan(far4, vec4(5e4))) * vec4(lessThan(off, vec4(0.03 * w + 0.02 + (mixed ? 0.0 : 2.5 * (r.y - r.x)))));
            if (mixed && !sky)
                wt *= vec4(lessThanEqual(off, abs(far4 - (w + min(other, 1e6) - own))));
            vec3 four = c0.rgb * wt.x + c1.rgb * wt.y + c2.rgb * wt.z + c3.rgb * wt.w;
            float add = wt.x + wt.y + wt.z + wt.w;
            if (add < 1e-4)
            {
                if (moves)
                    break;
                continue;
            }
#ifdef CQ_RAW_MOVES
            if (moves)
            {
                // Where the object was a frame earlier: the motion of its sample nearest to the place, and how far away that was
                float most = max(max(wt.x, wt.y), max(wt.z, wt.w));
                ivec2 o = wt.x == most ? ivec2(0) : wt.y == most ? ivec2(1, 0) : wt.z == most ? ivec2(0, 1) : ivec2(1);
                p.z = o.y == 0 ? (o.x == 0 ? far4.x : far4.y) : (o.x == 0 ? far4.z : far4.w);
                p.xy = uv - texelFetch(u_RawVelocity, t + o, 0).xy;
            }
#endif
            const vec3 luma = vec3(0.299, 0.587, 0.114);
            vec4 bright = sqrt(vec4(dot(c0.rgb, luma), dot(c1.rgb, luma), dot(c2.rgb, luma), dot(c3.rgb, luma)));
            if (k == 0)
            {
                float most = max(max(wt.x, wt.y), max(wt.z, wt.w));
                newest = wt.x == most ? vec3(a.x, a.y, bright.x) : wt.y == most ? vec3(c.x, a.y, bright.y) : wt.z == most ? vec3(a.x, c.y, bright.z) : vec3(c.x, c.y, bright.w);
            }
            else if (k >= kRawRecent)
            {
                if (near4.x && wt.x > 0.0) there = vec2(min(there.x, bright.x), max(there.y, bright.x)), count += 1.0;
                if (near4.y && wt.y > 0.0) there = vec2(min(there.x, bright.y), max(there.y, bright.y)), count += 1.0;
                if (near4.z && wt.z > 0.0) there = vec2(min(there.x, bright.z), max(there.y, bright.z)), count += 1.0;
                if (near4.w && wt.w > 0.0) there = vec2(min(there.x, bright.w), max(there.y, bright.w)), count += 1.0;
            }
            // What the surface shows may have changed (another page on a screen): the older frames may not add a colour the last three did not see. A line thinner than a sample is seen by one of three
            if (k < kRawRecent)
            {
                sum += four;
                lo = min(lo, min(min(wt.x > 0.0 ? c0.rgb : lo, wt.y > 0.0 ? c1.rgb : lo), min(wt.z > 0.0 ? c2.rgb : lo, wt.w > 0.0 ? c3.rgb : lo)));
                hi = max(hi, max(max(wt.x > 0.0 ? c0.rgb : hi, wt.y > 0.0 ? c1.rgb : hi), max(wt.z > 0.0 ? c2.rgb : hi, wt.w > 0.0 ? c3.rgb : hi)));
            }
            else
            {
                older += four;
                olderWeight += add;
            }
            weight += add;
            age += u_RawZoom[k].y * add;
        }
        if (weight < kRawLeast || age == 0.0)   // (0: only this frame shows the surface, it has just come into view)
            return false;
#ifdef CQ_RAW_MOVES
        if (touching > 0.02 * weight)
            return false;
#endif
        bool changed = u_RawLight == 1 || newest.z >= 0.0 && count > 1.5 && (newest.z < there.x - 0.05 || newest.z > there.y + 0.05);
        if (olderWeight > 0.0 && olderWeight < weight)
        {
            vec3 seen = clamp(sqrt(older / olderWeight), sqrt(lo) - 0.015, sqrt(hi) + 0.015);
            older = seen * seen * olderWeight;
        }
        sum = (sum + older) / weight;
        // Perhaps another picture: the pixel stays within the colours this frame shows around it. (Where two colours meet the newest samples can all lie on one side by chance, and both colours are
        // around it: nothing is cut off. Left to the history such pixels were dots along the edge)
        if (changed)
        {
            vec3 low = vec3(1e9), high = vec3(0.0);
            for (int k = 0; k < 9 * min(u_RawCount, 1); ++k)   // (not known at compile time: one read after the other, nine at once needed 44 more registers)
            {
                vec3 c = texelFetch(u_RawFrames, clamp(center + ivec2(k % 3, k / 3) - 1, ivec2(0), ivec2(inSize) - 1) + ivec2(u_RawPlace[0].zw), 0).rgb;
                low = min(low, c);
                high = max(high, c);
            }
            sum = clamp(sum, low, high);
        }
        sum = sqrt(sum);
        if (vignette < 1.0)
            sum = LinearToSRGB(clamp(mix(u_VignetteColor, SRGBToLinear(sum), vignette), 0.0, 1.0));
        if (u_HasFogDelta == 1)
            sum = max(sum + texelFetch(u_FogDelta, center, 0).rgb * (age / weight), vec3(0.0));
        if (s == 0)
            nearColor = sum;
        else
            farColor = sum;
    }
    color = mixed ? sqrt(mix(farColor * farColor, nearColor * nearColor, texelFetch(u_ExactShare, ivec2(gl_FragCoord.xy), 0).r)) : nearColor;
    return true;
}
