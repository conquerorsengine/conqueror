// The geometric edge and thin gap tests between internal samples of the edge mask (330 / 286): EdgeMask.cqsh (per output pixel) and
// EdgePairs.cqsh (Liste 1 item 9: every internal sample's pair with its right / lower neighbour once per frame)
uniform sampler2D u_EdgeDepth;      // scene depth (internal resolution)
uniform sampler2D u_EdgeNormal;     // scene normal (internal resolution, xy octahedral)
uniform int u_HasEdgeNormal = 0;
uniform vec2 u_EdgeNearFar = vec2(0.1, 1000.0);

vec3 EdgeOctDecode(vec2 e)
{
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    if (n.z < 0.0)
        n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return normalize(n);
}


float EdgeViewZ(float d)
{
    return 2.0 * u_EdgeNearFar.x * u_EdgeNearFar.y / max(u_EdgeNearFar.y + u_EdgeNearFar.x - (d * 2.0 - 1.0) * (u_EdgeNearFar.y - u_EdgeNearFar.x), 1e-6);
}

// A geometric edge between two internal samples (0..1): sky / object, a depth discontinuity or a normal
// crease
float EdgeBetween(ivec2 a, ivec2 b, ivec2 sz)
{
    a = clamp(a, ivec2(0), sz - 1);
    b = clamp(b, ivec2(0), sz - 1);
    float da = texelFetch(u_EdgeDepth, a, 0).r, db = texelFetch(u_EdgeDepth, b, 0).r;
    if ((da >= 1.0) != (db >= 1.0))
        return 1.0;
    if (da >= 1.0)
        return 0.0;
    float za = EdgeViewZ(da), zb = EdgeViewZ(db);
    float e = smoothstep(0.02, 0.06, abs(za - zb) / max(min(za, zb), 1e-3));
    if (u_HasEdgeNormal == 1)
        e = max(e, 1.0 - smoothstep(0.75, 0.9, dot(EdgeOctDecode(texelFetch(u_EdgeNormal, a, 0).xy), EdgeOctDecode(texelFetch(u_EdgeNormal, b, 0).xy))));
    return e;
}

// A thin gap at t: t (or t and t + dir) deeper than the samples on its two sides, the two sides at similar
// distances
float GapAt(ivec2 t, ivec2 dir, ivec2 sz)
{
    float zm = 1e9;
    {
        float d = texelFetch(u_EdgeDepth, clamp(t, ivec2(0), sz - 1), 0).r;
        zm = d >= 1.0 ? 1e9 : EdgeViewZ(d);
    }
    for (int wdt = 1; wdt <= 2; ++wdt)
    {
        ivec2 a = clamp(t - dir, ivec2(0), sz - 1), b = clamp(t + dir * wdt, ivec2(0), sz - 1);
        float da = texelFetch(u_EdgeDepth, a, 0).r, db = texelFetch(u_EdgeDepth, b, 0).r;
        if (da >= 1.0 || db >= 1.0)
            continue;
        float za = EdgeViewZ(da), zb = EdgeViewZ(db);
        float zin = zm;
        if (wdt == 2)
        {
            float d2 = texelFetch(u_EdgeDepth, clamp(t + dir, ivec2(0), sz - 1), 0).r;
            zin = min(zm, d2 >= 1.0 ? 1e9 : EdgeViewZ(d2));
        }
        float near = max(za, zb);
        // The threshold is the same as the geometric edge's (2 %): the gap between distant cubes is only a few
        // metres deeper than the front faces
        if (abs(za - zb) < 0.02 * min(za, zb) + 0.02 && zin - near > 0.02 * near + 0.02)
            return 1.0;
    }
    return 0.0;
}

