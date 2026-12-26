// The vertex stage of the TAA and TAAU programs that draw a frame together, drawn without vertex buffers. u_Regions 0: one triangle over the image; 1: two
// triangles for every 16x16 pixel region the map gives the value u_RegionValue (2: marked, 0: not marked; TAARegions.cqsh, TAAUPlainRegions.cqsh and
// TAAMoveRegions.cqsh, which also has 1: within reach of a moving object's shadow; 3: water or a moving transparent object in reach, the map's b),
// those of the other regions shrunk to a point outside
// the image. The program costs nothing where it is not needed: a triangle over the whole image that drops the unmarked pixels started it there
// all the same (RX 580: 0.25 ms of 0.34 with 6 % of the image marked)
uniform sampler2D u_RegionMask;
uniform int u_Regions = 0;
uniform int u_RegionValue = 2;
uniform vec2 u_Texel;
void main()
{
    vec2 pos = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    if (u_Regions == 1)
    {
        int region = gl_VertexID / 6, corner = gl_VertexID - 6 * region;
        int columns = textureSize(u_RegionMask, 0).x;
        ivec2 place = ivec2(region - region / columns * columns, region / columns);
        vec2 to = vec2(corner == 1 || corner == 2 || corner == 4 ? 1.0 : 0.0, corner == 2 || corner == 4 || corner == 5 ? 1.0 : 0.0);
        vec4 region4 = texelFetch(u_RegionMask, place, 0);
        pos = (region4.b > 0.5 ? 3 : int(region4.r * 2.0 + 0.5)) == u_RegionValue ? (vec2(place) + to) * 16.0 * u_Texel * 2.0 - 1.0 : vec2(2.0);
    }
    gl_Position = vec4(pos, 0.0, 1.0);
}
