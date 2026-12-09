// Tree wind (Tree Creator + Wind Zone). The tree's vertex weights are in the second UV channel: x branch bending (0 at
// the base of the trunk, 1 at the branch tips), y leaf / twig flutter. The PBR, motion vector (TAA) and shadow passes
// use the same function: the image, the shadow and the motion vector sway together (no trail in TAA)
uniform vec4 u_TreeWind = vec4(0.0);         // xyz: wind (world direction * strength), w: turbulence
uniform vec4 u_TreeWindParams = vec4(0.0);   // x: time (s), y: 1 = on, z: leaf flutter multiplier, w: tree height (m)

vec3 TreeWindOffset(vec3 worldPos, vec3 origin, vec2 weights, float t)
{
    vec3 wind = u_TreeWind.xyz;
    float strength = length(wind);
    vec3 dir = strength > 1e-4 ? wind / strength : vec3(1.0, 0.0, 0.0);
    float turb = u_TreeWind.w;
    vec3 side = normalize(cross(dir, vec3(0.0, 1.0, 0.0)) + vec3(1e-4, 0.0, 0.0));
    // Main sway: the tree bends along the wind and swings back and forth as the wind strengthens and weakens (a
    // different phase for each tree)
    float phase = dot(origin, vec3(0.131, 0.0, 0.173));
    float gust = 0.7 + 0.3 * sin(t * 0.83 + phase) * sin(t * 0.37 + phase * 1.7);
    // Turbulence: the branches sway on their own (phase by position)
    float sway = sin(t * 1.9 + phase + dot(worldPos, vec3(0.071, 0.023, 0.053)));
    float bend = weights.x;
    float height = max(u_TreeWindParams.w, 0.5);
    vec3 offset = (dir * (strength * gust + turb * sway * 0.25) + side * (turb * sway * 0.2)) * bend * height * 0.035;
    // A bending branch drops a little (as if keeping its length)
    offset.y -= dot(offset.xz, offset.xz) / height;
    // Leaf edge flutter: fast, small, different on each leaf
    float flutter = sin(t * 7.3 + dot(worldPos, vec3(2.31, 1.73, 2.93))) * weights.y * u_TreeWindParams.z * (0.35 * strength + 0.65 * turb) * 0.025;
    offset += vec3(0.0, flutter, 0.0) + side * (flutter * 0.6);
    return offset;
}
