// The vertex stage of screen passes that have nothing to do where nothing was drawn (occlusion, indirect light, reflections: the sky, and in augmented reality
// the camera picture, which is most of the screen of a phone). Drawn without vertex buffers: u_Regions 0: one triangle over the image; 1: only over the 16x16
// pixel regions with something drawn in them or right beside them (u_RegionValue 1) or over all the others (0); the target is cleared to what the pass writes
// without geometry, so the picture is the same. If at least half of the picture has something drawn in it, 1 is the triangle too, and 0 nothing. The fragment
// stage includes GeometryRegionUV.glsl.
// Eight regions of a row share two rectangles, a block of 8x8 that is wholly the pass's is one rectangle (a rectangle may go over a region of the other kind
// between two of its own): GeometryRegions.cqsh
uniform sampler2D u_RegionRects;
uniform sampler2D u_RegionWhole;
uniform int u_Regions = 0;
uniform int u_RegionValue = 1;
uniform vec2 u_RegionTexel;   // one pixel of the scene depth

void main()
{
    vec2 pos = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    if (u_Regions == 1)
    {
        if (texelFetch(u_RegionWhole, ivec2(0), 0).r > 0.5)
            pos = u_RegionValue == 1 && gl_VertexID < 3 ? pos : vec2(2.0);
        else
        {
            int rectangle = gl_VertexID / 6, corner = gl_VertexID - 6 * rectangle;
            ivec2 size = textureSize(u_RegionRects, 0);
            int eight = rectangle / 2, row = eight / size.x, column = eight - row * size.x;
            ivec4 runs = ivec4(texelFetch(u_RegionRects, ivec2(column, u_RegionValue == 1 ? row : row + size.y / 2), 0) * 255.0 + 0.5);
            int run = rectangle - 2 * eight == 0 ? runs.r : runs.g, left = run / 16, right = run - 16 * left;
            bool atRight = corner == 1 || corner == 2 || corner == 4, atTop = corner == 2 || corner == 4 || corner == 5;
            pos = right == 0 || runs.b == 0 ? vec2(2.0) : vec2(8 * column + (atRight ? right : left), row + (atTop ? runs.b : 0)) * 16.0 * u_RegionTexel * 2.0 - 1.0;
        }
    }
    gl_Position = vec4(pos, 0.0, 1.0);
}
