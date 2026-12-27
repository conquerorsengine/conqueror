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

bool CQ_RegionMine(ivec2 place, ivec2 size)
{
    if (place.x >= size.x || place.y >= size.y)
        return false;
    vec4 region = texelFetch(u_RegionMask, place, 0);
    if (u_PictureRegions == 1 && (region.a > 0.5 || u_RegionValue == 5))
        return u_RegionValue == (region.a > 0.5 ? 4 : region.a > 0.2 ? 5 : 0);
    return (region.b > 0.75 ? 3 : region.b > 0.25 ? 6 : int(region.r * 2.0 + 0.5)) == u_RegionValue;
}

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
        uint bits = 0u;
        int from[2] = int[2](8, 8), to[2] = int[2](0, 0), run = -1;   // the two runs: their first region and the one behind the last
        bool before = false;
        for (int x = 0; x < 8; ++x)
        {
            bool mine = CQ_RegionMine(first + ivec2(x, 0), size);
            if (mine)
            {
                bits |= 1u << uint(x);
                run = before ? run : min(run + 1, 1);
                from[run] = min(from[run], x);
                to[run] = x + 1;
            }
            before = mine;
        }
        int height = 1;
        if (bits == 255u)
        {
            // Is the whole block of 8x8 this program's? (as many rows as u_Regions * 8: a count the compiler does not know, it would read all of them at once)
            ivec2 block = ivec2(first.x, first.y / 8 * 8);
            bool whole = true;
            for (int y = 0; y < 8 * u_Regions && whole; ++y)
                for (int x = 0; x < 8; ++x)
                    whole = whole && CQ_RegionMine(block + ivec2(x, y), size);
            if (whole)
                height = first.y == block.y ? 8 : 0;   // the first row draws the block
        }
        v_RegionBits = bits;
        run = rectangle - 2 * eight;
        int left = run == 0 ? from[0] : from[1], right = run == 0 ? to[0] : to[1];
        bool atRight = corner == 1 || corner == 2 || corner == 4, atTop = corner == 2 || corner == 4 || corner == 5;
        pos = right == 0 || height == 0 ? vec2(2.0) : vec2(first + ivec2(atRight ? right : left, atTop ? height : 0)) * 16.0 * u_Texel * 2.0 - 1.0;
    }
    gl_Position = vec4(pos, 0.0, 1.0);
}
