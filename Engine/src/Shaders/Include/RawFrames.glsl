#include "Include/SceneDepth.glsl"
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
uniform sampler2D u_History;              // TAAU's previous output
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
// The few samples of a pixel (three or four) rarely lie around its middle: their mean is the colour of the place they lie around, up to half a pixel away, another one in every frame. The
// plane through them gives the colour of the middle itself (RawSlope), without another read: running up a ramp a fifth fewer pixels far from SSAA and less flicker, and
// the weights can be narrower than TAAU's for this frame's samples (-2.7), which keeps thin lines darker
const float kRawKernel = 3.6;
// On a line or an edge the samples along it say the same: they count far along it and only near across it. With the same weight in every direction a line of one pixel was a row of dots (each
// output column at 67 % has its own few samples near the line) and paler than SSAA's: running up a ramp 0.77 of its depth, now 0.93, and a tenth less error. Narrower across (6), a lit strip
// had too few samples in some pixels: a third more of them far from SSAA
const float kRawAlong = 1.0;
const float kRawAcross = 4.2;
// In a pixel with one surface the samples are weighted as SSAA weights its own, with Lanczos-2 (Downsample.cqsh): positive up to about a pixel from the middle, negative beyond. The positive
// weights above stand for the pixel's own area alone: nine tenths of the difference to SSAA were the same in every frame, a dark line of two pixels was 28 levels bright in its middle, SSAA's 19.
// The weights are exp(-1.8 t2) across a line, exp(-0.6 s2) along it (exp(-1.8 d2) where there is none), times a + b t2 (d2). SSAA's weights have the second moment 0. With one b for all
// pixels the few samples of eight frames, unevenly spread, had another one in each (every pixel of a level line has the same few heights: while the camera went down such a line counted up to
// 45 % too much); a and b come from the pixel's own samples, so that the weights add up to 1 and their second moment to kRawSecond. Without a line it is not 0: there it drew the grain of the
// surfaces too deep. kRawFew: that much of an even spread is assumed besides (few samples), with b / a = -kRawRing. (x: no line, y: a line)
const float kRawOne = 1.8;
const float kRawOneAlong = 0.6;
const vec2 kRawSecond = vec2(0.3, 0.06);
const vec2 kRawRing = vec2(0.7, 1.1);
const float kRawFew = 0.05;
const vec2 kRawLine = vec2(3e-4, 3e-3);   // from which to which strength (the squared differences of the previous picture's 4x4 around the place)
const int kRawRecent = 4;         // the older frames' mean stays within the colours these see (three can miss a line of half a pixel one after the other: it was broken in a tenth of its columns)
const float kRawThere = 0.75;     // output pixels: samples this near to each other saw the same place
const float kRawLeast = 0.005;    // a surface that covers a small part of the pixel has few samples near the pixel's middle, but they are nearer to its colour than the history
#ifdef CQ_RAW_MOVES
bool g_Moves = false;             // a surface of the pixel moves by itself
const float kRawShadow = 16000.0; // u_RawVelocity.x from here on: ground a moving shadow reaches (16384 + 1024 times the frames its sample holds), y is its distance (its a is 0)
const float kRawMoves = 0.05;     // output pixels a frame: an object that keeps its place on the screen (the weapon while the player stands) has a history nobody resamples

// Whose are the samples of the surface at this distance in this frame: 1 of something that stands still, -1 of an object that moves by itself, 0 of neither (in reach of a moving shadow, just
// uncovered). The one of the 3x3 nearest to the pixel counts. 0 too where two of them meet at this distance: at the edge of a moving
// shadow (it reaches a little further than its volume), and where an object touches the ground, the depth cannot tell whose part of the pixel is whose (the flat foot of a moving target had
// gaps, made of the ground's samples)
// 2: still ground in reach of a moving shadow that slides slowly on the screen (RawFrame.cqsh); moved.x is then for how many frames its samples hold
float RawOwner(float own, float slack, vec2 at, ivec2 last, out vec2 moved)
{
    float least = 1e9, leastShadow = 1e9, owner = 0.0;
    ivec2 shadow = ivec2(-1);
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
            float z = CQ_SCENE_DEPTH(texelFetch(u_Depth, n, 0).r);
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
        if (a == 0.0 && dot(d, d) < leastShadow)
        {
            leastShadow = dot(d, d);
            shadow = n;
        }
    }
    if (lowest == 0.0 && shadow.x >= 0 && u_RawZoom[0].z > 0.0)   // (the edge of the reach: ground on both sides)
    {
        float frames = texelFetch(u_RawVelocity, shadow + ivec2(u_RawPlace[0].zw), 0).x;
        if (frames > kRawShadow)
        {
            moved = vec2((frames - 16384.0) / 1024.0, 0.0);
            return 2.0;
        }
    }
    if (lowest != highest)
        owner = 0.0;
    moved = owner < 0.0 ? texelFetch(u_RawVelocity, t + ivec2(u_RawPlace[0].zw), 0).xy : vec2(0.0);
    return owner;
}
#endif

#ifdef CQ_RAW_MOVES
// The distance of a sample in reach of a moving shadow (0: none, or the shadow moves too fast)
float RawShadowFar(ivec2 t)
{
    vec2 v = texelFetch(u_RawVelocity, t, 0).xy;
    return v.x > kRawShadow ? v.y : 0.0;
}
#endif

#ifdef CQ_RAW_MOVES
// The colour (squared) of the surface at this distance from this frame's samples alone: what a moving object has just uncovered has no older ones, but the object's own part of the pixel has.
// Left to the history the whole pixel took the object's colour from inside its outline (a column of wood outside the dark frame of a moving target board, in three frames of ten)
bool RawNow(float own, float other, float slack, vec2 at, ivec2 last, vec2 ratio, out vec3 sum)
{
    sum = vec3(0.0);
    float weight = 0.0;
    ivec2 c = ivec2(floor(at));
    for (int k = 0; k < 9; ++k)
    {
        ivec2 n = clamp(c + ivec2(k % 3, k / 3) - 1, ivec2(0), last);
        vec4 a = texelFetch(u_RawFrames, n + ivec2(u_RawPlace[0].zw), 0);
        if (a.a > 0.0 && a.a < 2.0 * kRawCovered)
            return false;
        float z = CQ_SCENE_DEPTH(texelFetch(u_Depth, n, 0).r), far = z >= 1.0 ? 6e4 : min(u_ProjZ.y / (z * 2.0 - 1.0 + u_ProjZ.x), 6e4), off = abs(far - min(own, 6e4));
        if (a.a < 0.0 || off >= slack || off > abs(far - other))
            continue;
        vec2 d = (vec2(n) + 0.5 - at) * ratio;
        float w = exp2(-1.442695 * dot(d, d));
        sum += a.rgb * w;
        weight += w;
    }
    sum /= max(weight, 1e-6);
    return weight > 1e-4;
}
#endif

// From the squared colours without the vignette to what the screen shows
vec3 RawShown(vec3 color)
{
    color = sqrt(color);
    float vignette = u_Vignette.z > 0.0 ? VignetteAt(v_UV) : 1.0;
    return vignette < 1.0 ? LinearToSRGB(clamp(mix(u_VignetteColor, SRGBToLinear(color), vignette), 0.0, 1.0)) : color;
}

vec3 RawGradient(vec4 q)
{
    vec2 g = vec2(q.y + q.z - q.x - q.w, q.x + q.y - q.z - q.w);
    return vec3(g.x * g.x, g.x * g.y, g.y * g.y);
}

// The direction in which the picture changes least at the place where the surface was, along a line or an edge: xy its unit vector times the square root of z, z how much of a line it is (0..1).
// From the structure tensor of the previous picture (TAAU's output, green): the sums of the gradients' products in its 4x4 (five of the 2x2 blocks)
vec3 RawDirection(vec2 uv)
{
    if (any(lessThan(uv, vec2(0.005))) || any(greaterThan(uv, vec2(0.995))))
        return vec3(0.0);
    vec2 b = floor(uv / u_OutTexel - 0.5) * u_OutTexel, two = 2.0 * u_OutTexel;
    vec4 q00 = textureGather(u_History, b, 1), q10 = textureGather(u_History, b + vec2(two.x, 0.0), 1);
    vec4 q01 = textureGather(u_History, b + vec2(0.0, two.y), 1), q11 = textureGather(u_History, b + two, 1);
    // (a gather's x is its upper left, y the upper right, z the lower right, w the lower left)
    vec4 middle = vec4(q01.z, q11.w, q10.x, q00.y);
    vec3 tensor = RawGradient(q00) + RawGradient(q10) + RawGradient(q01) + RawGradient(q11) + 2.0 * RawGradient(middle);
    float half2 = 0.5 * (tensor.x - tensor.z), root = sqrt(half2 * half2 + tensor.y * tensor.y), most = 0.5 * (tensor.x + tensor.z) + root;
    vec2 n = half2 >= 0.0 ? vec2(half2 + root, tensor.y) : vec2(tensor.y, root - half2);
    if (dot(n, n) < 1e-16)
        return vec3(0.0);
    float one = root / (most - root);   // 1: all gradients in one direction, 0: a corner, a crossing or noise
    float line = smoothstep(kRawLine.x, kRawLine.y, most) * one * one;
    return vec3(vec2(-n.y, n.x) * sqrt(line / dot(n, n)), line);
}

// How much the plane through the samples (their centroid: off) rises from the pixel's middle to the place 'to' (the least squares, a little flattened: samples on one line say nothing about the other direction)
vec3 RawSlope(vec2 off, vec2 to, vec3 spread, vec3 alongX, vec3 alongY, vec3 mean)
{
    spread += vec3(0.02 - off.x * off.x, -off.x * off.y, 0.02 - off.y * off.y);
    alongX -= mean * off.x;
    alongY -= mean * off.y;
    vec2 s = vec2(spread.z * to.x - spread.y * to.y, spread.x * to.y - spread.y * to.x) / (spread.x * spread.z - spread.y * spread.y);
    return alongX * s.x + alongY * s.y;
}

#ifndef CQ_RAW_MOVES
// 1 / distance of what the pixel shows (its middle distance; 0: the sky)
float RawInverse(ivec2 at)
{
    vec2 r = texelFetch(u_ExactRange, clamp(at, ivec2(0), textureSize(u_ExactRange, 0) - 1), 0).rg;
    return r.x > 1e29 ? 0.0 : 0.5 / r.x + 0.5 / r.y;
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
    float near = mixed ? r.x : 2.0 / (1.0 / r.x + 1.0 / r.y);
    for (int s = 0; s < (mixed ? 2 : 1); ++s)
    {
        float own = s == 0 ? near : r.y, other = s == 0 ? r.y : r.x;
        bool sky = own > 1e29;
        vec4 p = u_InvViewProjNow * vec4(v_UV * 2.0 - 1.0, sky ? 0.999999 : u_ProjZ.y / own - u_ProjZ.x, 1.0);
        float now = 1.0 / p.w;
        p = vec4(p.xyz / p.w, 1.0);   // (the 1 is known: one register less)
        if (s == 0)
        {
            // Does the exact depth show what the scene shows here (it knows nothing of billboards and textures with holes)
            vec2 g = vec2(base) * u_InTexel, gx = vec2(u_InTexel.x, 0.0), gy = vec2(0.0, u_InTexel.y);
            vec4 a = CQ_SCENE_DEPTH(textureGather(u_Depth, g, 0)), b = CQ_SCENE_DEPTH(textureGather(u_Depth, g + gx, 0)), c = CQ_SCENE_DEPTH(textureGather(u_Depth, g + gy, 0)), d = CQ_SCENE_DEPTH(textureGather(u_Depth, g + u_InTexel, 0));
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
        vec2 moved = vec2(0.0);
        float holds = 0.0;   // in reach of a moving shadow: the number of frames that show it at its place
        if (!sky)
        {
            float owner = RawOwner(own, slack, (v_UV + u_JitterUV) * inSize, ivec2(inSize) - 1, moved);
            if (owner == 0.0)
            {
                if (s == 0 || !g_Moves || !RawNow(own, other, slack, (v_UV + u_JitterUV) * inSize, ivec2(inSize) - 1, ratio, farColor))
                    return false;
                farColor = RawShown(farColor);
                break;
            }
            if (owner > 1.5)
                holds = moved.x;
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
        // How much farther or nearer the surface can be within the pixel, how far behind (before) it the other one is
        float plane = mixed ? 0.0 : 2.5 * (r.y - r.x), gap = min(other, 1e6) - own;
        vec2 before = vec2(-1.0);
#ifdef CQ_RAW_MOVES
        if (moves)
            before = p.xy - moved;
        else
#endif
        if (u_RawCount > 1)   // (row 3 to 5: the previous frame's)
        {
            float w = dot(u_RawRows[5], p);
            before = w > 0.0 ? vec2(dot(u_RawRows[3], p), dot(u_RawRows[4], p)) / w * 0.5 + 0.5 : before;
        }
        vec3 line = RawDirection(before);
        bool one = !mixed;
#ifndef CQ_RAW_MOVES
        // The samples of an older frame go where the surface's slope puts them. A floor, a ceiling or a wall slides past at another speed in every row: with the size alone the samples at a
        // pixel's border lay up to a fifth of a pixel beside their place
        vec2 rise = vec2(0.0);   // of 1 / distance, per output pixel (the smaller one of both sides: beside an edge the surface's own)
        if (one && !sky)
        {
            ivec2 at = ivec2(gl_FragCoord.xy);
            float here = 1.0 / own;
            vec2 up = vec2(RawInverse(at + ivec2(1, 0)), RawInverse(at + ivec2(0, 1))) - here, down = here - vec2(RawInverse(at - ivec2(1, 0)), RawInverse(at - ivec2(0, 1)));
            rise = vec2(abs(up.x) < abs(down.x) ? up.x : down.x, abs(up.y) < abs(down.y) ? up.y : down.y);
        }
#endif
        vec3 ringSum = vec3(0.0), ringAt = vec3(0.0);   // the samples' colours and places times t2 (z: t2 t2)
        float kernel = one ? kRawOne : mix(kRawKernel, kRawAcross, line.z);
        vec3 sum = vec3(0.0), older = vec3(0.0), lo = vec3(1e9), hi = vec3(-1e9);
        float weight = 0.0, olderWeight = 0.0, age = 0.0, touching = 0.0;
        // Did the surface change its picture? This frame's sample nearest to the pixel (its place, its brightness) against what the older frames saw at that very place: the darkest and the lightest
        vec3 newest = vec3(0.0, 0.0, -1.0);
        vec2 there = vec2(1e9, -1e9);
        float count = 0.0;
        vec2 around = vec2(0.0);                                                 // for the plane: the samples' places, their products, and with the colours
        vec3 spread = vec3(0.0), alongX = vec3(0.0), alongY = vec3(0.0);
        for (int k = 0; k < min(u_RawCount, kRawFrames); ++k)
        {
            if (moves && (u_RawZoom[k].z == 0.0 || u_RawZoom[k].y != float(k)))
                break;
#ifdef CQ_RAW_MOVES
            if (holds > 0.0 && u_RawZoom[k].y >= holds)
                break;
#endif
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
            vec2 size = ratio * (w / now * u_RawZoom[k].x), a = -f * size, ex = vec2(size.x, 0.0), ey = vec2(0.0, size.y);
#ifndef CQ_RAW_MOVES
            // (m: how far the place moves in that frame's picture with 1 / distance; the inverse of size + m rise)
            vec3 far = vec3(dot(u_RawRows[k * 3], u_InvViewProjNow[2]), dot(u_RawRows[k * 3 + 1], u_InvViewProjNow[2]), dot(u_RawRows[k * 3 + 2], u_InvViewProjNow[2]));
            vec2 m = (far.xy - (uv * 2.0 - 1.0) * far.z) * (u_ProjZ.y * now / w * 0.5) * inSize * size;
            m /= max(1.0 + dot(rise, m), 0.25);
            a -= m * dot(rise, a);
            ex -= m * (rise.x * size.x);
            ey -= m * (rise.y * size.y);
#endif
            // (along2: the squared distance along the line, across2 across it or, without a line, in every direction)
            vec4 px = a.x + vec4(0.0, ex.x, ey.x, ex.x + ey.x), py = a.y + vec4(0.0, ex.y, ey.y, ex.y + ey.y);
            vec4 along2 = px * line.x + py * line.y;
            along2 *= along2;
            vec4 across2 = px * px + py * py - along2;
            vec4 wt = exp2(-1.442695 * (kernel * across2 + (kernel - (one ? kRawOne - kRawOneAlong : kRawAcross - kRawAlong)) * along2));
            vec4 c0 = texelFetch(u_RawFrames, t, 0), c1 = texelFetch(u_RawFrames, t + ivec2(1, 0), 0);
            vec4 c2 = texelFetch(u_RawFrames, t + ivec2(0, 1), 0), c3 = texelFetch(u_RawFrames, t + ivec2(1, 1), 0);
            vec4 far4 = vec4(c0.a, c1.a, c2.a, c3.a) * (moves ? -1.0 : 1.0);
#ifdef CQ_RAW_MOVES
            if (holds > 0.0 && u_RawZoom[k].z > 0.0)
            {
                if (far4.x == 0.0) far4.x = RawShadowFar(t);
                if (far4.y == 0.0) far4.y = RawShadowFar(t + ivec2(1, 0));
                if (far4.z == 0.0) far4.z = RawShadowFar(t + ivec2(0, 1));
                if (far4.w == 0.0) far4.w = RawShadowFar(t + ivec2(1, 1));
            }
#endif
            vec4 off = abs(far4 - w);
#ifdef CQ_RAW_MOVES
            // An object at this distance was seen here: thinner than a sample (that foot) this frame may have missed it
            if (!moves && !sky)
                touching += dot(wt, vec4(lessThan(abs(far4 + w), vec4(slack))));
#endif
            if (sky)
                wt *= vec4(greaterThan(far4, vec4(5e4)));
            else
                wt *= vec4(lessThan(off, vec4(min(0.03 * w + 0.02 + plane, 5e4 - w))));   // (5e4: the sky's samples are farther)
            if (mixed && !sky)
                wt *= vec4(lessThanEqual(off, abs(far4 - (w + gap))));
#ifdef CQ_RAW_MOVES
            if (moves && max(max(wt.x, wt.y), max(wt.z, wt.w)) > 0.0)
            {
                // (before the colours' sums: afterwards the program needed 148 registers instead of 128)
                // Where the object was a frame earlier: the motion of its sample nearest to the place, and how far away that was
                float most = max(max(wt.x, wt.y), max(wt.z, wt.w));
                ivec2 o = wt.x == most ? ivec2(0) : wt.y == most ? ivec2(1, 0) : wt.z == most ? ivec2(0, 1) : ivec2(1);
                p.z = o.y == 0 ? (o.x == 0 ? far4.x : far4.y) : (o.x == 0 ? far4.z : far4.w);
                p.xy = uv - texelFetch(u_RawVelocity, t + o, 0).xy;
            }
#endif
            // The sums of the right two, the lower two and all four samples: their places differ by one step in x, one in y
            vec3 p2 = c2.rgb * wt.z, p3 = c3.rgb * wt.w, right = c1.rgb * wt.y + p3, lower = p2 + p3, four = c0.rgb * wt.x + p2 + right;
            vec4 lobe = wt * across2;
            float lobes = lobe.x + lobe.y + lobe.z + lobe.w;
            ringSum += c0.rgb * lobe.x + c1.rgb * lobe.y + c2.rgb * lobe.z + c3.rgb * lobe.w;
            ringAt += vec3(a * lobes + ex * (lobe.y + lobe.w) + ey * (lobe.z + lobe.w), dot(lobe, across2));
            float addRight = wt.y + wt.w, addLower = wt.z + wt.w, add = wt.x + wt.z + addRight;
            if (add < 1e-4)
            {
                if (moves)
                    break;
                continue;
            }
            around += a * add + ex * addRight + ey * addLower;
            spread += vec3(a.x * a.x, a.x * a.y, a.y * a.y) * add + vec3((2.0 * a.x + ex.x) * ex.x, a.x * ex.y + ex.x * (a.y + ex.y), (2.0 * a.y + ex.y) * ex.y) * addRight
                + vec3((2.0 * a.x + ey.x) * ey.x, a.x * ey.y + ey.x * (a.y + ey.y), (2.0 * a.y + ey.y) * ey.y) * addLower + vec3(2.0 * ex.x * ey.x, ex.x * ey.y + ey.x * ex.y, 2.0 * ex.y * ey.y) * wt.w;
            alongX += four * a.x + right * ex.x + lower * ey.x;
            alongY += four * a.y + right * ex.y + lower * ey.y;
            const vec3 luma = vec3(0.299, 0.587, 0.114);   // (squared, as the colours)
            if (k == 0)
            {
                vec4 bright = vec4(dot(c0.rgb, luma), dot(c1.rgb, luma), dot(c2.rgb, luma), dot(c3.rgb, luma));
                float most = max(max(wt.x, wt.y), max(wt.z, wt.w));
                newest = wt.x == most ? vec3(px.x, py.x, bright.x) : wt.y == most ? vec3(px.y, py.y, bright.y) : wt.z == most ? vec3(px.z, py.z, bright.z) : vec3(px.w, py.w, bright.w);
            }
            else if (k >= kRawRecent)
            {
                vec4 bright = vec4(dot(c0.rgb, luma), dot(c1.rgb, luma), dot(c2.rgb, luma), dot(c3.rgb, luma));
                vec4 nx = px - newest.x, ny = py - newest.y;
                vec4 seen = vec4(lessThan(nx * nx + ny * ny, vec4(kRawThere * kRawThere))) * vec4(greaterThan(wt, vec4(0.0)));
                vec4 darkest = bright + (1.0 - seen) * 1e9, lightest = bright * seen;
                there = vec2(min(there.x, min(min(darkest.x, darkest.y), min(darkest.z, darkest.w))), max(there.y, max(max(lightest.x, lightest.y), max(lightest.z, lightest.w))));
                count += dot(seen, vec4(1.0));
            }
            // What the surface shows may have changed (another page on a screen): the older frames may not add a colour the last four did not see. A line thinner than a sample is seen by one of four
            if (k < kRawRecent)
            {
                sum += four;
                // (a sample that does not count is replaced by the mean of those that do: it lies between them)
                vec3 mean = four / add;
                vec3 v0 = wt.x > 0.0 ? c0.rgb : mean, v1 = wt.y > 0.0 ? c1.rgb : mean, v2 = wt.z > 0.0 ? c2.rgb : mean, v3 = wt.w > 0.0 ? c3.rgb : mean;
                lo = min(lo, min(min(v0, v1), min(v2, v3)));
                hi = max(hi, max(max(v0, v1), max(v2, v3)));
            }
            else
            {
                older += four;
                olderWeight += add;
            }
            weight += add;
            age += u_RawZoom[k].y * add;
        }
        // Perhaps only this frame shows the surface: it has just come into view, or it is thinner than a sample and the others missed it. Its few samples are nearer to it than the history, which
        // has what was there before (the top of a target's foot was white in one frame, the ground's colour)
        if (weight < kRawLeast || u_RawCount < 2)
            return false;
#ifdef CQ_RAW_MOVES
        if (touching > 0.02 * weight)
            return false;
#endif
        newest.z = newest.z < 0.0 ? -1.0 : sqrt(newest.z);
        there = sqrt(max(there, vec2(0.0)));
        bool changed = u_RawLight == 1 || newest.z >= 0.0 && count > 1.5 && (newest.z < there.x - 0.05 || newest.z > there.y + 0.05);
        vec2 off = around / weight;
        // (two surfaces share the pixel: each covers a part of it, and the samples' own middle is nearer to that part's than the pixel's is)
        vec3 slope = vec3(0.0);
        if (!mixed)
        {
            vec3 mean = (sum + older) / weight;
            // (the weights 1 + bend (t2 - second): second is the mean of t2, the fourth moment what is left of t2 t2)
            float second = (spread.x + spread.z - line.x * line.x * spread.x - 2.0 * line.x * line.y * spread.y - line.y * line.y * spread.z) / weight, fourth = ringAt.z / weight - second * second;
            float ring = mix(kRawRing.x, kRawRing.y, line.z), bend = mix(kRawSecond.x, kRawSecond.y, line.z) - second - kRawFew * ring / max(1.0 - ring * second, 0.15);
            bend = clamp(bend / (fourth + kRawFew), -3.0, 0.0);
            slope = RawSlope(off, off + bend * (ringAt.xy / weight - second * off), spread / weight, alongX / weight, alongY / weight, mean) - bend * (ringSum / weight - second * mean);
        }
        if (olderWeight > 0.0 && olderWeight < weight)
        {
            vec3 seen = clamp(sqrt(older / olderWeight), sqrt(lo) - 0.015, sqrt(hi) + 0.015);
            older = seen * seen * olderWeight;
        }
        sum = (sum + older) / weight;
        sum = clamp(sum - slope, min(lo, sum), max(hi, sum));   // within the colours of the last frames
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
        sum = RawShown(sum);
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
