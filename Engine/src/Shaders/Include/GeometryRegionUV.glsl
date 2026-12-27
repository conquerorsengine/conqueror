// The fragment stage of the passes drawn with GeometryRegionVertex.glsl: the place in the image comes from the pixel, not from the rectangle's corners. A
// half-resolution pixel lies exactly between two texels of the depth, and the rounding of the interpolated place (another one for every rectangle) decided
// which of them was read
uniform vec2 u_PixelUV;   // 1 / the target's size
#define v_UV (gl_FragCoord.xy * u_PixelUV)
