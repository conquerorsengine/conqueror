// Ray Traced GI (dynamic global illumination like Lumen): sampling the light probe grid around the camera.
// Every probe carries the irradiance gathered from the rays traced into the scene's BVH (an octahedral 8x8 tile, 6x6 inner + border) and the distance to the surfaces
// (a 16x16 tile, mean + mean of squares; a Chebyshev test for visibility, no light leaks from behind walls).
// The probes are on a world grid (cell * spacing); the volume slides with the camera cell by cell, and the probe data stays in place like a ring buffer
// (cell mod count). The tiles are laid out in a 2D atlas: the y layers are blocks side by side / one below another in the atlas.
// Forward shader: the parameters are in the frame constants (FrameData.glsl, GIVolume0..2); the Ray Traced GI compute shaders
// define CQ_GI_COMPUTE and use uniforms with the same names (the probes see the previous frame's light: multiple bounces)

#ifdef CQ_GI_COMPUTE
uniform vec4 u_GIVolume0;
uniform vec4 u_GIVolume1;
uniform vec4 u_GIVolume2;
#define CQ_GI_V0 u_GIVolume0
#define CQ_GI_V1 u_GIVolume1
#define CQ_GI_V2 u_GIVolume2
#else
#define CQ_GI_V0 CQ_Frame.GIVolume0
#define CQ_GI_V1 CQ_Frame.GIVolume1
#define CQ_GI_V2 CQ_Frame.GIVolume2
#endif

#if defined(CQ_TEXTURE_BUDGET_16) && !defined(CQ_GI_COMPUTE)
// GPUs limited to 16 textures (the WebGPU default, WebGL 2 / mobile): the forward shaders do not sample dynamic GI (3 textures
// fewer). The Ray Traced GI compute shaders (CQ_GI_COMPUTE) use few textures: the full path for them (the slot / tile helpers)
vec3 CQ_GIIrradianceVis(vec3 P, vec3 N, vec3 V, out float coverage, out float skyVisibility)
{
    coverage = 0.0;
    skyVisibility = 1.0;
    return vec3(0.0);
}
vec3 CQ_GIIrradiance(vec3 P, vec3 N, vec3 V, out float coverage)
{
    coverage = 0.0;
    return vec3(0.0);
}
#else
uniform sampler2D u_GIIrradiance;   // irradiance atlas (octahedral, square-root encoded; a: sky visibility)
uniform sampler2D u_GIDistance;     // distance atlas (mean, mean of squares)
uniform sampler2D u_GIProbeData;    // per probe: xyz offset (m), w state (0 empty, 1 active, 2 inside geometry)

#define CQ_GI_IRR_TILE 8
#define CQ_GI_DIST_TILE 16
// The irradiance atlas is in square-root space (half floats are precise enough; the blending is perceptually even, no exponent when
// sampling)

// Positive mod: cell -> probe slot
ivec3 CQ_GISlot(ivec3 cell, ivec3 counts)
{
    return cell - counts * ivec3(floor(vec3(cell) / vec3(counts)));
}

// The slot's atlas tile position (in tiles): x + Cx * (y % k), z + Cz * (y / k)
ivec2 CQ_GITile(ivec3 slot, ivec3 counts, int layerColumns)
{
    return ivec2(slot.x + counts.x * (slot.y % layerColumns), slot.z + counts.z * (slot.y / layerColumns));
}

float CQ_GISignNotZero(float v) { return v >= 0.0 ? 1.0 : -1.0; }

vec2 CQ_GIOctEncode(vec3 n)
{
    n /= max(abs(n.x) + abs(n.y) + abs(n.z), 1e-8);
    vec2 e = n.xy;
    if (n.z < 0.0)
        e = (1.0 - abs(n.yx)) * vec2(CQ_GISignNotZero(n.x), CQ_GISignNotZero(n.y));
    return e;
}

vec3 CQ_GIOctDecode(vec2 e)
{
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}

// The texture coordinate inside a tile (atlas uv): the inner texels 1..tile-2, the border texels copy with
// wrapping for bilinear. e: the octahedral code (0..1)
vec2 CQ_GIAtlasUVEnc(ivec2 tile, vec2 e, int tileSize, vec2 atlasSize)
{
    float inner = float(tileSize - 2);
    vec2 texel = vec2(tile * tileSize) + 1.0 + e * inner;
    return texel / atlasSize;
}

vec2 CQ_GIAtlasUV(ivec2 tile, vec3 dir, int tileSize, vec2 atlasSize)
{
    return CQ_GIAtlasUVEnc(tile, CQ_GIOctEncode(dir) * 0.5 + 0.5, tileSize, atlasSize);
}

// The irradiance a surface with normal N at point P receives (E / π; multiplied by the albedo). V: from the surface to the camera.
// coverage: 0 = outside the volume / no probes (the caller falls back to the old ambient light), 1 = full; a soft transition in
// the last cell at the volume's edge. skyVisibility: the share of the rays around N (the cosine lobe) that reach the sky (0
// indoors: the sky reflection turns off too)
vec3 CQ_GIIrradianceVis(vec3 P, vec3 N, vec3 V, out float coverage, out float skyVisibility)
{
    coverage = 0.0;
    skyVisibility = 1.0;
    vec4 v0 = CQ_GI_V0, v1 = CQ_GI_V1, v2 = CQ_GI_V2;
    float spacing = v0.w;
    if (spacing <= 0.0)
        return vec3(0.0);
    ivec3 minCell = ivec3(floor(v0.xyz + 0.5));
    ivec3 counts = ivec3(floor(v1.xyz + 0.5));
    int layerColumns = max(int(v1.w + 0.5), 1);
    // Escaping its own surface: a point offset along the normal and toward the camera (relative to
    // the spacing)
    vec3 biased = P + (N * v2.x + V * v2.y) * spacing;
    vec3 g = biased / spacing;
    vec3 lo = vec3(minCell), hi = vec3(minCell + counts - ivec3(1));
    vec3 dLo = g - lo, dHi = hi - g;
    float edge = min(min(min(dLo.x, dLo.y), dLo.z), min(min(dHi.x, dHi.y), dHi.z));
    if (edge <= 0.0)
        return vec3(0.0);
    ivec3 base = ivec3(floor(g));
    base = clamp(base, minCell, minCell + counts - ivec3(2));
    vec3 alpha = clamp(g - vec3(base), 0.0, 1.0);
    vec2 irrSize = vec2(textureSize(u_GIIrradiance, 0));
    vec2 distSize = vec2(textureSize(u_GIDistance, 0));
    vec2 encN = CQ_GIOctEncode(N) * 0.5 + 0.5;   // the irradiance direction is the same in the 8 probes
    vec3 sum = vec3(0.0);
    float wsum = 0.0, visSum = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        ivec3 off = ivec3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
        ivec3 cell = base + off;
        ivec3 slot = CQ_GISlot(cell, counts);
        ivec2 tile = CQ_GITile(slot, counts, layerColumns);
        vec4 pd = texelFetch(u_GIProbeData, tile, 0);
        if (pd.w < 0.5 || pd.w > 1.5)
            continue;   // not updated yet or inside geometry
        vec3 probePos = vec3(cell) * spacing + pd.xyz;
        vec3 tri = mix(1.0 - alpha, alpha, vec3(off));
        float w = max(tri.x * tri.y * tri.z, 1e-5);
        // The direction and distance from the probe to the (offset) point
        vec3 probeToPoint = biased - probePos;
        float dist = length(probeToPoint);
        vec3 dirFromProbe = dist > 1e-5 ? probeToPoint / dist : -N;
        // A probe behind contributes little (soft)
        float wrap = (dot(-dirFromProbe, N) + 1.0) * 0.5;
        w *= wrap * wrap + 0.2;
        // Visibility: the distance from the probe to the point is compared with the probe's surface distance
        // distribution in that direction (Chebyshev)
        vec2 m = textureLod(u_GIDistance, CQ_GIAtlasUV(tile, dirFromProbe, CQ_GI_DIST_TILE, distSize), 0.0).rg;
        float mean = m.x;
        float variance = abs(m.y - mean * mean);
        float visibility = 1.0;
        if (dist > mean)
        {
            float d = dist - mean;
            visibility = variance / (variance + d * d);
            visibility = visibility * visibility * visibility;
        }
        w *= max(visibility, 0.05);
        // Very small weights are suppressed (leaks)
        const float crush = 0.2;
        if (w < crush)
            w *= (w * w) / (crush * crush);
        vec4 texel = textureLod(u_GIIrradiance, CQ_GIAtlasUVEnc(tile, encN, CQ_GI_IRR_TILE, irrSize), 0.0);
        vec3 irr = max(texel.rgb, vec3(0.0));   // blended in square-root space (RTXGI)
        sum += irr * w;
        visSum += clamp(texel.a, 0.0, 1.0) * w;
        wsum += w;
    }
    if (wsum <= 1e-6)
        return vec3(0.0);
    vec3 r = sum / wsum;
    coverage = clamp(edge, 0.0, 1.0);
    skyVisibility = visSum / wsum;
    return r * r;
}

vec3 CQ_GIIrradiance(vec3 P, vec3 N, vec3 V, out float coverage)
{
    float vis;
    return CQ_GIIrradianceVis(P, N, V, coverage, vis);
}
#endif
