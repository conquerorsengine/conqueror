// The vertex stage of the TAA and TAAU programs that draw a frame together, drawn without vertex buffers. u_Regions 0: one triangle over the image; 1: over
// the 16x16 pixel regions the map gives the value u_RegionValue (2: marked, 0: not marked; TAARegions.cqsh, TAAUPlainRegions.cqsh and
// TAAMoveRegions.cqsh, which also has 1: within reach of a moving object's shadow; 3: water or a moving transparent object in reach, the map's b; 6: the
// same in an otherwise plain region, b 0.5).
// The program costs nothing where it is not needed: a triangle over the whole image that drops the unmarked pixels started it there
// all the same (RX 580: 0.25 ms of 0.34 with 6 % of the image marked).
// Eight regions of a row have two rectangles: the first run of the program's regions, and from the second run to the last (v_RegionBits tells the fragment
// stage which of them are its own: Include/TAARegionBits.glsl). A block of 8x8 that is wholly the program's is one rectangle. With a rectangle per region (49000
// vertices at 1080p) the vertices waited for registers held by the pixels of a long program: the full TAA, near a transparent object over most of the image, took
// 2.4 to 3.2 ms by regions and 1.9 in one triangle; with one rectangle around the program's regions of every 8x8 block the pixels between them were started
// for nothing (a hundred walking characters: 1.1 ms instead of 0.7; RX 580)
uniform sampler2D u_RegionMask;
uniform int u_Regions = 0;
uniform int u_RegionValue = 2;
uniform int u_PictureRegions = 0;   // 1: the map's a marks regions with nothing but the AR camera picture: 4 (TAAPicture.cqsh); 0.4: 5, those that may hold some of it
uniform vec2 u_Texel;
flat out uint v_RegionBits;   // bit k: the region k of its eight is this program's

#include "Include/RegionRun.glsl"

// The row's regions of the eight from first on that are this program's (bit k: region k), and whether the whole block of 8x8 around them is (asked only of a full row)
#ifdef CQ_REGION_MAP_RED
#include "Include/GatherCompat.glsl"
// The map has one channel (TAAU: TAAUPlainRegions.cqsh, TAAUStillRegions.cqsh): the block is read with sixteen reads that are asked for together. The loops below read one region after the
// other, and the vertices waited for up to 72 reads: 0.058 ms of a draw at 1099x595, 0.027 like this (RX 580)
// Four regions at 2 x, 2 y of the block, as bits of its lower (x) and upper (y) half, eight to a row
uvec2 CQ_Four(vec4 r, int x, int y)   // (textureGather: x (0, 1), y (1, 1), z (1, 0), w (0, 0))
{
    bvec4 mine = equal(ivec4(r * 2.0 + 0.5), ivec4(u_RegionValue));
    uint bits = ((mine.w ? 1u : 0u) | (mine.z ? 2u : 0u) | (mine.x ? 256u : 0u) | (mine.y ? 512u : 0u)) << uint(2 * x + 16 * (y % 2));
    return y < 2 ? uvec2(bits, 0u) : uvec2(0u, bits);
}
#define CQ_READ(x, y) textureGather(u_RegionMask, (vec2(block) + vec2(2 * x + 1, 2 * y + 1)) / vec2(size), 0)
uint CQ_RegionRow(ivec2 first, ivec2 size, out bool whole)
{
    ivec2 block = ivec2(first.x, first.y / 8 * 8);
    vec4 a0 = CQ_READ(0, 0), a1 = CQ_READ(1, 0), a2 = CQ_READ(2, 0), a3 = CQ_READ(3, 0), b0 = CQ_READ(0, 1), b1 = CQ_READ(1, 1), b2 = CQ_READ(2, 1), b3 = CQ_READ(3, 1);
    vec4 c0 = CQ_READ(0, 2), c1 = CQ_READ(1, 2), c2 = CQ_READ(2, 2), c3 = CQ_READ(3, 2), d0 = CQ_READ(0, 3), d1 = CQ_READ(1, 3), d2 = CQ_READ(2, 3), d3 = CQ_READ(3, 3);
    uvec2 map = CQ_Four(a0, 0, 0) | CQ_Four(a1, 1, 0) | CQ_Four(a2, 2, 0) | CQ_Four(a3, 3, 0) | CQ_Four(b0, 0, 1) | CQ_Four(b1, 1, 1) | CQ_Four(b2, 2, 1) | CQ_Four(b3, 3, 1)
              | CQ_Four(c0, 0, 2) | CQ_Four(c1, 1, 2) | CQ_Four(c2, 2, 2) | CQ_Four(c3, 3, 2) | CQ_Four(d0, 0, 3) | CQ_Four(d1, 1, 3) | CQ_Four(d2, 2, 3) | CQ_Four(d3, 3, 3);
    // what lies outside of the map (a read there gives its edge)
    ivec2 inside = size - block;
    if (inside.x < 8)
        map &= uvec2(((1u << uint(inside.x)) - 1u) * 0x01010101u);
    if (inside.y < 8)
        map &= uvec2(inside.y >= 4 ? 0xFFFFFFFFu : (1u << uint(8 * inside.y)) - 1u, inside.y <= 4 ? 0u : (1u << uint(8 * (inside.y - 4))) - 1u);
    whole = map.x == 0xFFFFFFFFu && map.y == 0xFFFFFFFFu;
    int row = first.y - block.y;
    return ((row < 4 ? map.x : map.y) >> uint(8 * (row % 4))) & 255u;
}
#else
bool CQ_RegionMine(ivec2 place, ivec2 size)
{
    if (place.x >= size.x || place.y >= size.y)
        return false;
    vec4 region = texelFetch(u_RegionMask, place, 0);
    if (u_PictureRegions == 1 && (region.a > 0.5 || u_RegionValue == 5))
        return u_RegionValue == (region.a > 0.5 ? 4 : region.a > 0.2 ? 5 : 0);
    return (region.b > 0.75 ? 3 : region.b > 0.25 ? 6 : int(region.r * 2.0 + 0.5)) == u_RegionValue;
}
uint CQ_RegionRow(ivec2 first, ivec2 size, out bool whole)
{
    uint bits = 0u;
    for (int x = 0; x < 8; ++x)
        if (CQ_RegionMine(first + ivec2(x, 0), size))
            bits |= 1u << uint(x);
    // (as many rows as u_Regions * 8: a count the compiler does not know, it would read all of them at once)
    whole = bits == 255u;
    for (int y = 0; y < 8 * u_Regions && whole; ++y)
        for (int x = 0; x < 8; ++x)
            whole = whole && CQ_RegionMine(ivec2(first.x + x, first.y / 8 * 8 + y), size);
    return bits;
}
#endif

void main()
{
    vec2 pos = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    v_RegionBits = 255u;
    if (u_Regions == 1)
    {
        ivec2 size = textureSize(u_RegionMask, 0);
        int rectangle = gl_VertexID / 6, corner = gl_VertexID - 6 * rectangle;
        int eight = rectangle / 2, across = (size.x + 7) / 8;
        ivec2 first = ivec2(8 * (eight - eight / across * across), eight / across);
        bool whole;
        v_RegionBits = CQ_RegionRow(first, size, whole);
        int left, right;
        CQ_RegionRun(v_RegionBits, rectangle != 2 * eight, left, right);
        int height = whole ? (first.y % 8 == 0 ? 8 : 0) : 1;   // the first row draws the block
        bool atRight = corner == 1 || corner == 2 || corner == 4, atTop = corner == 2 || corner == 4 || corner == 5;
        pos = right == 0 || height == 0 ? vec2(2.0) : vec2(first + ivec2(atRight ? right : left, atTop ? height : 0)) * 16.0 * u_Texel * 2.0 - 1.0;
    }
    gl_Position = vec4(pos, 0.0, 1.0);
}
