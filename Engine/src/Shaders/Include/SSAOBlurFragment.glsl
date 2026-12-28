#include "Include/SceneDepth.glsl"
#include "Include/ControlFlow.glsl"
#include "Include/GatherCompat.glsl"
#include "Include/AOUpsample.glsl"

layout(location = 0) out float FragAO;
#include "Include/GeometryRegionUV.glsl"
uniform sampler2D u_AO;        // half resolution
uniform sampler2D u_Depth;     // full resolution
uniform vec2 u_TexelSize;
uniform vec2 u_NearFar = vec2(0.1, 1000.0);
// The scale of the spatial weight: with temporal upscaling (TAAU, FSR 2 ...) the AO is computed at the internal resolution, and the
// 5x5's footprint on screen widens by 1 / scale. With 1 / scale² the filter's width in output pixels stays the same as at native
// resolution (286: the occlusion between distant cubes came out shallower and wider, the gaps looked paler than with native TAA)
uniform float u_SpatialScale = 1.0;
// Liste 4 item 4: the world boxes of the opaque objects that moved this or the previous frame (min, max pairs). Within u_AOReach of one the
// spatial weight blends to u_WideScale (the wide blur of SSAA: clean in one frame, while TAA cannot average the narrow blur's noise there)
uniform vec4 u_MovingBoxes[64];
uniform int u_MovingBoxCount = 0;
uniform mat4 u_InvViewProj;
uniform float u_AOReach = 1.0;
uniform float u_WideScale = 1.0;
// Which boxes a pixel can be in reach of: a bit for each one in the slices of the screen's width (xy: the lower and the upper half), its height (zw) and, from 32 on, of the distance (xy)
uniform vec4 u_MovingCells[64];
uniform float u_MovingFarthest = 1e9;   // nothing farther away is in reach of a box

uint BoxesInReach(ivec2 depthTexel, vec2 depthSize, float viewZ)
{
    ivec2 c = clamp(ivec2((vec2(depthTexel) + 0.5) / depthSize * 32.0), ivec2(0), ivec2(31));
    int k = clamp(int(floor(log2(max(viewZ, 1e-3)) * 4.0 + 8.0)), 0, 31);
    uvec2 bits = uvec2(u_MovingCells[c.x].xy) & uvec2(u_MovingCells[c.y].zw) & uvec2(u_MovingCells[32 + k].xy);
    return bits.x | (bits.y << 16u);
}

// The distance of a world point to the nearest of these moving boxes (0 inside)
float MovingBoxDistance(vec3 p, uint boxes)
{
    float best = 1e18;
    for (int k = 0; k < 32 && boxes != 0u; ++k)
    {
        int i = int(floatBitsToUint(float(boxes & (~boxes + 1u))) >> 23u) - 127;   // the lowest bit's place (WebGL 2 has no findLSB): the exponent of the power of two it is
        boxes &= boxes - 1u;
        vec3 lo = u_MovingBoxes[2 * i].xyz, hi = u_MovingBoxes[2 * i + 1].xyz;
        vec3 away = max(max(lo - p, p - hi), vec3(0.0));
        best = min(best, dot(away, away));
    }
    return sqrt(best);
}

// The spatial weight at a pixel: the wide one near a moving object
float SpatialScale(ivec2 depthTexel, vec2 depthSize, float d, float viewZ)
{
    CQ_BRANCH if (u_MovingBoxCount == 0 || viewZ > u_MovingFarthest)
        return u_SpatialScale;
    uint boxes = BoxesInReach(depthTexel, depthSize, viewZ);
    CQ_BRANCH if (boxes == 0u)
        return u_SpatialScale;
    vec4 wp = u_InvViewProj * vec4((vec2(depthTexel) + 0.5) / depthSize * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    float near = 1.0 - smoothstep(0.5 * u_AOReach, u_AOReach, MovingBoxDistance(wp.xyz / wp.w, boxes));
    return mix(u_SpatialScale, u_WideScale, near);
}

#ifdef CQ_AO_FULL
// Liste 4 item 2: the occlusion at the depth's own resolution (Full Resolution, the default): the neighbours are read in 2 x 2 blocks (textureGather)
// and with the narrow weight of temporal anti-aliasing only the 3 x 3 counts. 51 separate reads per pixel before, 9 now (19 with the wide weight). With the weight of temporal upscaling at 67 %
// the 3 x 3 and the four texels two steps away on the axes count (13 reads)
vec4 ViewDepths(vec4 d)
{
    vec4 z = 2.0 * u_NearFar.x * u_NearFar.y / max(u_NearFar.y + u_NearFar.x - (d * 2.0 - 1.0) * (u_NearFar.y - u_NearFar.x), vec4(1e-6));
    return mix(z, vec4(-1.0), greaterThanEqual(d, vec4(1.0)));
}

// The smaller of the two sides' differences (none: 0)
float Slope(float centre, float before, float after)
{
    float a = before < 0.0 ? 1e9 : centre - before, b = after < 0.0 ? 1e9 : after - centre;
    float s = abs(a) < abs(b) ? a : b;
    return abs(s) > 1e8 ? 0.0 : s;
}

void main()
{
    ivec2 c = ivec2(gl_FragCoord.xy);
    vec2 size = vec2(textureSize(u_Depth, 0));
    vec2 texel = 1.0 / size, at = vec2(c);
    // Blocks: a the pixel, its left and lower neighbours, b the right ones, e the upper ones, f the upper right corner. In a block x is the upper
    // left, y the upper right, z the lower right, w the lower left texel
    vec4 da = CQ_SCENE_DEPTH(textureGather(u_Depth, at * texel, 0));
    if (da.y >= 1.0)
    {
        FragAO = 1.0;
        return;
    }
    vec4 za = ViewDepths(da);
    vec4 zb = ViewDepths(CQ_SCENE_DEPTH(textureGather(u_Depth, (at + vec2(2.0, 0.0)) * texel, 0)));
    vec4 ze = ViewDepths(CQ_SCENE_DEPTH(textureGather(u_Depth, (at + vec2(0.0, 2.0)) * texel, 0)));
    float zc = za.y;
    // The surface's slope on screen: the smaller difference of the two sides (at an edge the other
    // surface is not looked at)
    float gx = Slope(zc, za.x, zb.x), gy = Slope(zc, za.z, ze.z);
    float spatial = SpatialScale(c, size, da.y, zc);
    float toTol = 1.0 / (0.02 * zc + 0.02);
    CQ_BRANCH if (spatial > 6.5)
    {
        // The weight of what is left out is below 1e-4 (exp(-0.88 spatial)) beyond the 3 x 3, below 8e-4 (exp(-1.1 spatial)) beyond the four texels on the axes, together 0.3 % of the sum: less
        // than a tenth of a level where the occlusion changes by a tenth
        float zf = ViewDepths(CQ_SCENE_DEPTH(textureGather(u_Depth, (at + 2.0) * texel, 0))).w;
        vec4 oa = textureGather(u_AO, at * texel, 0);
        vec4 ob = textureGather(u_AO, (at + vec2(2.0, 0.0)) * texel, 0);
        vec4 oe = textureGather(u_AO, (at + vec2(0.0, 2.0)) * texel, 0);
        float of = textureGather(u_AO, (at + 2.0) * texel, 0).w;
        float side = exp(-0.22 * spatial), corner = side * side;
        // The four sides (left, right, lower, upper), then the four corners (lower left, lower right, upper left, upper right)
        vec4 zs = vec4(za.x, zb.x, za.z, ze.z), zk = vec4(za.w, zb.w, ze.w, zf);
        vec4 rs = (zs - zc - vec4(-gx, gx, -gy, gy)) * toTol, rk = (zk - zc - vec4(-gx - gy, gx - gy, gy - gx, gx + gy)) * toTol;
        vec4 ws = mix(side * exp(-rs * rs), vec4(0.0), lessThan(zs, vec4(0.0)));
        vec4 wk = mix(corner * exp(-rk * rk), vec4(0.0), lessThan(zk, vec4(0.0)));
        float shown = oa.y + dot(ws, vec4(oa.x, ob.x, oa.z, oe.z)) + dot(wk, vec4(oa.w, ob.w, oe.w, of)), all = 1.0 + dot(ws, vec4(1.0)) + dot(wk, vec4(1.0));
        CQ_BRANCH if (spatial <= 10.5)
        {
            // Two steps to the left, right, down and up (the right and the upper one are in the blocks already)
            ivec2 left = ivec2(max(c.x - 2, 0), c.y), lower = ivec2(c.x, max(c.y - 2, 0));
            vec2 z2 = ViewDepths(CQ_SCENE_DEPTH(vec4(texelFetch(u_Depth, left, 0).r, texelFetch(u_Depth, lower, 0).r, 1.0, 1.0))).xy;
            vec4 zf4 = vec4(z2.x, zb.y, z2.y, ze.y), rf = (zf4 - zc - 2.0 * vec4(-gx, gx, -gy, gy)) * toTol;
            vec4 wf = mix(corner * corner * exp(-rf * rf), vec4(0.0), lessThan(zf4, vec4(0.0)));
            shown += dot(wf, vec4(texelFetch(u_AO, left, 0).r, ob.y, texelFetch(u_AO, lower, 0).r, oe.y));
            all += dot(wf, vec4(1.0));
        }
        FragAO = shown / all;
        return;
    }
    // The whole 5 x 5 in nine blocks (their seventh to ninth texels beyond it have no weight)
    float sum = 0.0;
    float wsum = 0.0;
    for (int k = 0; k < 9; ++k)
    {
        vec2 o = vec2(k % 3, k / 3) * 2.0 - 2.0;   // the lower left texel of the block, from the pixel
        vec2 uv = (at + o + 1.0) * texel;
        vec4 z = ViewDepths(CQ_SCENE_DEPTH(textureGather(u_Depth, uv, 0)));
        vec4 ox = vec4(o.x, o.x + 1.0, o.x + 1.0, o.x), oy = vec4(o.y + 1.0, o.y + 1.0, o.y, o.y);
        vec4 rel = (z - (zc + gx * ox + gy * oy)) * toTol;
        vec4 w = exp(-0.22 * spatial * (ox * ox + oy * oy) - rel * rel);
        w = mix(w, vec4(0.0), lessThan(z, vec4(0.0)));
        w = mix(w, vec4(0.0), greaterThan(max(ox, oy), vec4(2.5)));
        sum += dot(textureGather(u_AO, uv, 0), w);
        wsum += dot(w, vec4(1.0));
    }
    FragAO = sum / wsum;
}
#else
float DepthAt(ivec2 t, ivec2 hsz, ivec2 fsz)
{
    float d = CQ_SCENE_DEPTH(texelFetch(u_Depth, AOSourceTexel(clamp(t, ivec2(0), hsz - 1), hsz, fsz), 0).r);
    return d >= 1.0 ? -1.0 : AOViewDepth(d, u_NearFar);
}

void main()
{
    ivec2 hsz = textureSize(u_AO, 0);
    ivec2 fsz = textureSize(u_Depth, 0);
    ivec2 c = ivec2(gl_FragCoord.xy);
    float zc = DepthAt(c, hsz, fsz);
    if (zc < 0.0)
    {
        FragAO = 1.0;
        return;
    }
    // The surface's slope on screen: the smaller difference of the two sides (at an edge the other
    // surface is not looked at)
    float zl = DepthAt(c - ivec2(1, 0), hsz, fsz), zr = DepthAt(c + ivec2(1, 0), hsz, fsz);
    float zb = DepthAt(c - ivec2(0, 1), hsz, fsz), zt = DepthAt(c + ivec2(0, 1), hsz, fsz);
    float gx = 0.0, gy = 0.0;
    {
        float dl = zl < 0.0 ? 1e9 : zc - zl, dr = zr < 0.0 ? 1e9 : zr - zc;
        float db = zb < 0.0 ? 1e9 : zc - zb, dt = zt < 0.0 ? 1e9 : zt - zc;
        gx = abs(dl) < abs(dr) ? dl : dr;
        gy = abs(db) < abs(dt) ? db : dt;
        if (abs(gx) > 1e8) gx = 0.0;
        if (abs(gy) > 1e8) gy = 0.0;
    }
    ivec2 ft = AOSourceTexel(c, hsz, fsz);
    float spatial = SpatialScale(ft, vec2(fsz), CQ_SCENE_DEPTH(texelFetch(u_Depth, ft, 0).r), zc);
    float tol = 0.02 * zc + 0.02;
    float sum = 0.0;
    float wsum = 0.0;
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 t = clamp(c + ivec2(x, y), ivec2(0), hsz - 1);
            float z = DepthAt(t, hsz, fsz);
            if (z < 0.0)
                continue;
            float rel = (z - (zc + gx * float(x) + gy * float(y))) / tol;
            float w = exp(-0.22 * spatial * float(x * x + y * y)) * exp(-rel * rel);
            sum += texelFetch(u_AO, t, 0).r * w;
            wsum += w;
        }
    }
    FragAO = wsum > 1e-5 ? sum / wsum : texelFetch(u_AO, c, 0).r;
}
#endif
