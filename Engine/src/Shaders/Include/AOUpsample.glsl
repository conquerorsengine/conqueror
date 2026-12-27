#include "Include/SceneDepth.glsl"
// 326: depth-aware upsampling of half-resolution ambient occlusion (SSAO / ray-traced AO) (like Unreal's GTAO and HDRP's AO). The AO
// texture used to be upsampled bilinearly: at an object's edge the occlusion spilled 1-2 pixels onto the background (the sky, the
// distant floor), and grey halos showed around distant objects in the AO view. Each inner AO texel was computed at the (2i + 1) texel of
// the full-resolution depth (the SSAO.cqsh alignment): the four neighbouring texels are summed with bilinear weight x closeness to this
// pixel's distance. nearFar: the projection's near / far plane (for the view distance)

float AOViewDepth(float d, vec2 nearFar)
{
    float z = d * 2.0 - 1.0;
    return 2.0 * nearFar.x * nearFar.y / max(nearFar.y + nearFar.x - z * (nearFar.y - nearFar.x), 1e-6);
}

// the full-resolution depth texel at which AO texel t was computed
ivec2 AOSourceTexel(ivec2 t, ivec2 aoSize, ivec2 depthSize)
{
    return clamp(ivec2((vec2(t) + 0.5) * vec2(depthSize) / vec2(aoSize)), ivec2(0), depthSize - 1);
}

float SampleAOUpsampled(sampler2D ao, sampler2D depth, vec2 uv, vec2 nearFar)
{
    ivec2 fsz = textureSize(depth, 0);
    ivec2 hsz = textureSize(ao, 0);
    float dc = CQ_SCENE_DEPTH(texelFetch(depth, clamp(ivec2(uv * vec2(fsz)), ivec2(0), fsz - 1), 0).r);
    if (dc >= 1.0)
        return 1.0;   // the sky is not occluded (the occlusion of an object at the edge used to spill onto the sky)
    float zc = AOViewDepth(dc, nearFar);
    vec2 p = uv * vec2(hsz) - 0.5;
    ivec2 b = ivec2(floor(p));
    vec2 f = p - vec2(b);
    float sum = 0.0, wsum = 0.0;
    float nearest = 1.0, nearestDiff = 1e30;
    for (int k = 0; k < 4; ++k)
    {
        ivec2 o = ivec2(k & 1, k >> 1);
        ivec2 t = clamp(b + o, ivec2(0), hsz - 1);
        float bw = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);
        float dt = CQ_SCENE_DEPTH(texelFetch(depth, AOSourceTexel(t, hsz, fsz), 0).r);
        float diff = dt >= 1.0 ? 1e9 : abs(AOViewDepth(dt, nearFar) - zc) / (0.02 * zc + 0.02);
        float a = texelFetch(ao, t, 0).r;
        float w = (bw + 1e-3) * exp(-diff * diff);
        sum += a * w;
        wsum += w;
        if (diff < nearestDiff)
        {
            nearestDiff = diff;
            nearest = a;
        }
    }
    // None of the four texels is on this surface (an object thinner than a pixel): the occlusion of the
    // one closest in distance
    return wsum > 1e-4 ? sum / wsum : nearest;
}
