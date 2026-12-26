#include "Include/GatherCompat.glsl"

layout(location = 0) out vec4 Tile;
uniform sampler2D u_Depth;
uniform sampler2D u_Velocity;
uniform int u_HasVelocity = 0;
#ifdef CQ_MOTION_MASK
uniform sampler2D u_Mask;    // MovingShadowMask.cqsh: r a moving shadow volume, b an opaque object moving this frame
#endif
uniform sampler2D u_Tiles;   // the first step's result
uniform int u_Spread = 0;    // 0: the first step (r an object velocity or a mark in the 4x4 pixels, g / b their smallest / largest depth, a the mask set), 1: the second one
uniform float u_Near = 0.1;
uniform float u_Far = 1000.0;

float LinearDepth(float d)
{
    float z = d * 2.0 - 1.0;
    return 2.0 * u_Near * u_Far / max(u_Far + u_Near - z * (u_Far - u_Near), 1e-6);
}

void main()
{
    ivec2 t = ivec2(gl_FragCoord.xy);
    if (u_Spread == 1)
    {
        // The tile and its eight neighbours: at least the three pixels around it
        ivec2 last = textureSize(u_Tiles, 0) - 1;
        vec4 m = vec4(0.0, 1.0, 0.0, 0.0);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                vec4 n = texelFetch(u_Tiles, clamp(t + ivec2(x, y), ivec2(0), last), 0);
                m = vec4(max(m.r, n.r), min(m.g, n.g), max(m.ba, n.ba));
            }
        Tile = vec4(max(m.r, 0.25 * m.a), LinearDepth(m.b) > LinearDepth(m.g) * 1.0799 + 0.0199 ? 1.0 : 0.0, 0.0, 0.0);
        return;
    }
    vec2 texel = 1.0 / vec2(textureSize(u_Depth, 0));
    vec4 lo = vec4(1.0), hi = vec4(0.0), nearest = vec4(1e9), mark = vec4(0.0);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x)
        {
            vec2 corner = vec2(t * 4 + ivec2(x, y) * 2 + 1) * texel;   // the corner between 2x2 pixels
            vec4 d = textureGather(u_Depth, corner, 0);
            lo = min(lo, d);
            hi = max(hi, d);
            if (u_HasVelocity == 1)
            {
                nearest = min(nearest, textureGather(u_Velocity, corner, 0));
                mark = max(mark, textureGather(u_Velocity, corner, 3));
            }
        }
    float masked = 0.0;
#ifdef CQ_MOTION_MASK
    vec4 most = vec4(0.0);
    for (int k = 0; k < 4; ++k)
    {
        vec2 corner = vec2(t * 4 + ivec2(k & 1, k >> 1) * 2 + 1) * texel;
        most = max(most, max(textureGather(u_Mask, corner, 0), textureGather(u_Mask, corner, 2)));
    }
    masked = any(greaterThan(most, vec4(0.5))) ? 1.0 : 0.0;
#endif
    bool object = u_HasVelocity == 1 && (any(lessThan(nearest, vec4(5000.0))) || any(greaterThan(mark, vec4(1.5))));
    Tile = vec4(object ? 1.0 : 0.0, min(min(lo.x, lo.y), min(lo.z, lo.w)), max(max(hi.x, hi.y), max(hi.z, hi.w)), masked);
}
