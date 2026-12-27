#include "Include/SceneDepth.glsl"
#include "Include/Common.glsl"

layout(location = 0) out float FragAO;
#include "Include/GeometryRegionUV.glsl"

uniform sampler2D u_Depth;
uniform mat4 u_Projection;
uniform mat4 u_InvProjection;
uniform vec2 u_DepthTexel;     // 1/size of the full-resolution depth
uniform float u_Radius = 0.6;
uniform float u_Intensity = 1.0;
uniform float u_Power = 1.5;
uniform float u_Time = 0.0;
uniform int u_NoiseFrame = 0;   // 0: the sample rotation pattern is fixed on screen; else it moves with this frame number (the AO debug view with a temporal AA)
// 340: the number of sample sets (1..4). With settings that strengthen the occlusion (high Intensity x Power; Unity HDRP's upper limit
// is Intensity 4, Radius 5 m) the noise of 16 samples was amplified and stayed speckled even after the blur (dots in wide halos and on
// a light floor). The 16-sample kernel is rotated around the normal and sampled 2-4 times: the noise drops at the source, and thin
// occlusion (between the cubes) does not blur. 1 in the default and template settings (no change)
uniform int u_Sets = 1;
// The nearest depth of every 4x4 block of u_Depth and the texels around it (DepthTiles.cqsh): most samples have nothing in front of them, and their block says
// so. Close to a surface the samples lie far apart on the screen (0.6 m around a floor 2 m away: hundreds of pixels) and nearly every one of them missed the
// texture cache (looking at the floor, 1080p, RX 580: 2.59 ms, now 0.98)
uniform sampler2D u_Tiles;
uniform int u_HasTiles = 0;

// (a projection's inverse: x and y come from the place alone, z and w from the depth alone; the other products of the matrix are zeros)
vec3 ViewPos(vec2 uv)
{
    vec3 ndc = vec3(uv, SampleDepth(u_Depth, uv)) * 2.0 - 1.0;
    vec4 v = vec4(ndc.xy * vec2(u_InvProjection[0][0], u_InvProjection[1][1]), ndc.z * vec2(u_InvProjection[2][2], u_InvProjection[2][3])) + u_InvProjection[3];
    return v.xyz / v.w;
}

// A view space vector's clip space x, y and w: the products of a perspective matrix that are not zero
vec3 ClipXYW(vec3 v) { return vec3(v.xy * vec2(u_Projection[0][0], u_Projection[1][1]) + v.z * u_Projection[2].xy, -v.z); }

vec3 ReconstructNormal(vec2 uv, vec3 p)
{
    // Pick the neighbour with the smallest derivative: the correct normal at edges
    vec3 r = ViewPos(uv + vec2(u_DepthTexel.x, 0.0)) - p;
    vec3 l = p - ViewPos(uv - vec2(u_DepthTexel.x, 0.0));
    vec3 t = ViewPos(uv + vec2(0.0, u_DepthTexel.y)) - p;
    vec3 b = p - ViewPos(uv - vec2(0.0, u_DepthTexel.y));
    vec3 dx = abs(r.z) < abs(l.z) ? r : l;
    vec3 dy = abs(t.z) < abs(b.z) ? t : b;
    return normalize(cross(dx, dy));
}

const vec3 KERNEL[16] = vec3[](
    vec3( 0.5381, 0.1856, 0.4319), vec3( 0.1379, 0.2486, 0.4430),
    vec3( 0.3371, 0.5679, 0.0057), vec3(-0.6999,-0.0451, 0.0019),
    vec3( 0.0689,-0.1598, 0.8547), vec3( 0.0560, 0.0069, 0.1843),
    vec3(-0.0146, 0.1402, 0.0762), vec3( 0.0100,-0.1924, 0.0344),
    vec3(-0.3577,-0.5301, 0.4358), vec3(-0.3169, 0.1063, 0.0158),
    vec3( 0.0103,-0.5869, 0.0046), vec3(-0.0897,-0.4940, 0.3287),
    vec3( 0.7119,-0.0154, 0.0918), vec3(-0.0533, 0.0596, 0.5411),
    vec3( 0.0352,-0.0631, 0.5460), vec3(-0.4776, 0.2847, 0.0271)
);

void main()
{
    // A half-resolution pixel centre falls between two texels of the full-resolution depth: align to the nearest
    // texel centre. The neighbour differences (the normal reconstruction) then correspond to a whole texel; since
    // depth textures cannot be filtered linearly on OpenGL ES (NEAREST), with an unaligned read the neighbour and the
    // centre fell on the same texel and the normal broke.
    vec2 uv = (floor(v_UV / u_DepthTexel) + 0.5) * u_DepthTexel;
    float depth = CQ_SCENE_DEPTH(texture(u_Depth, uv).r);
    if (depth >= 0.99999)
    {
        FragAO = 1.0;
        return;
    }
    vec3 p = ViewPos(uv);
    vec3 n = ReconstructNormal(uv, p);

    float noise = InterleavedGradientNoise(gl_FragCoord.xy + 5.588238 * float(u_NoiseFrame)) * 6.2831853;
    float radius = u_Radius;
    float occlusion = 0.0;
    vec3 centreClip = ClipXYW(p);
    // Liste 4 item 2: what does not depend on the sample is computed once. The view space z of a depth d is (a d + b) / (c d + e): a projection's z and w do
    // not depend on the place on screen
    vec4 toZ = vec4(2.0 * u_InvProjection[2][2], u_InvProjection[3][2] - u_InvProjection[2][2], 2.0 * u_InvProjection[2][3], u_InvProjection[3][3] - u_InvProjection[2][3]);
    float toReach = 1.0 / radius;
    vec2 depthSize = vec2(textureSize(u_Depth, 0));
    // Only where the radius covers more than 60 pixels: in smaller ones the depth itself lies in the cache
    bool nearSurface = u_HasTiles == 1 && 0.5 * u_Projection[1][1] * radius * depthSize.y > 60.0 * -p.z;
    ivec2 lastTile = textureSize(u_Tiles, 0) - 1;
    // The nearest occluder that counts (the viewmodel rule below)
    float occluderLimit = -p.z >= 0.7 ? -0.7 : max(-0.7, p.z + 0.06);
#ifdef CQ_SSAO_SINGLE
    // One set of samples (the default and the template settings): a constant, so the shader has no outer loop (0.59.3: the Windows ARM64 runner's software
    // renderer (WARP) crashed in its pixel shader JIT on the nested loops; with one set the editor lives, CI diagnosis arm64diag-2 / 4)
    const int sets = 1;
#else
    int sets = clamp(u_Sets, 1, 4);
#endif
    for (int set = 0; set < sets; ++set)
    {
    // Every set rotates the kernel by 2pi / the set count more around the normal
    float angle = noise + 6.2831853 * float(set) / float(sets);
    vec3 rnd = vec3(cos(angle), sin(angle), 0.0);
    vec3 tangent = normalize(rnd - n * dot(rnd, n));
    vec3 bitangent = cross(n, tangent);
    // The sphere's axes in clip space: a sample's clip position is a sum of three products, not two matrices per sample
    mat3 axes = mat3(ClipXYW(tangent * radius), ClipXYW(bitangent * radius), ClipXYW(n * radius));
    for (int i = 0; i < 16; ++i)
    {
        float scale = float(i + 1) / 16.0;
        scale = mix(0.1, 1.0, scale * scale);
        vec3 k = KERNEL[i] * scale;
        vec3 clip = centreClip + axes * k;
        float sampleZ = -clip.z;
        // 0.59.3: no "continue" in this nested loop. On the Windows ARM64 runner (WARP, Microsoft's software renderer) the pixel shader JIT
        // (d3d10warp PixelJITProcessor::ExecuteJIT) crashed the editor with an access violation on this loop; the same conditions as nested ifs
        // (CI diagnosis: without the continue, with one set or with 4 samples the editor lives)
        // (on the screen: x and y within -w .. w)
        if (all(lessThanEqual(abs(clip.xy), vec2(abs(clip.z)))))
        {
            vec2 at = clip.xy * (0.5 / clip.z) + 0.5;
            // Is anything in the block 2 cm in front of the sample (the test below, a hair wider)?
            bool possible = true;
            if (nearSurface)
            {
                float blockDepth = texelFetch(u_Tiles, min(ivec2(at * depthSize * 0.25), lastTile), 0).r;
                possible = (toZ.x * blockDepth + toZ.y) / (toZ.z * blockDepth + toZ.w) >= sampleZ + 0.0199;
            }
            float sceneZ = -1e30;
            if (possible)
            {
                float sceneDepth = SampleDepth(u_Depth, at);
                sceneZ = (toZ.x * sceneDepth + toZ.y) / (toZ.z * sceneDepth + toZ.w);
            }
            // An occluder closer than 0.7 m to the camera (first-person hands, the gun) does not occlude a farther surface (like
            // Unreal's First Person primitives and the separate weapon pass in games): when aiming close to a wall a speckled dark
            // halo was drawn on the wall around the hand, and when the hand was pulled back a dark speckled trail stayed on the
            // wall where the hand had been. The hands' own occlusion (both near) is kept. 402: also when the surface itself is near (the
            // camera pressed against a wall, the round tiled cylinder): an occluder nearer than 0.7 m that is more than 6 cm in front of the
            // surface is the viewmodel; the hands drew a sandy dark halo on the cylinder beside them (the noise of the samples, which TAA
            // could not settle while the hands swayed). The hands' own occlusion (fingers, palm and the grip within a few centimetres) is
            // kept
            // (skipped: nearer than 0.7 m and, if the surface is nearer too, more than 6 cm in front of it)
            if (sceneZ <= occluderLimit)
            {
                // Distance limit: an occluding surface counts fully within the radius and drops to zero at twice the radius. It used to
                // be smoothed with (radius / difference): an object standing 1 m in front of a surface (first-person hands, the gun)
                // still counted as ~57 % occlusion and drew a dark halo around its silhouette on the surface behind; after aiming and
                // releasing, this halo stayed in the TAA history as dark lines where the hand had been. Corner and contact occlusion
                // (difference smaller than the radius) does not change
                float beyond = clamp(abs(p.z - sceneZ) * toReach - 1.0, 0.0, 1.0);   // smoothstep(radius, 2 radius, difference)
                occlusion += sceneZ >= sampleZ + 0.02 ? 1.0 - beyond * beyond * (3.0 - 2.0 * beyond) : 0.0;
            }
        }
    }
    }
    float ao = 1.0 - (occlusion / (16.0 * float(sets))) * u_Intensity;
    FragAO = pow(clamp(ao, 0.0, 1.0), u_Power);
}
