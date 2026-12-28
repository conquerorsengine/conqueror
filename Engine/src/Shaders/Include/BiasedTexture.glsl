// CQ_BiasedTexture(map, uv, bias): texture(map, uv, bias) that reads the right mip level on every graphics card.
// An Apple graphics card reads no finer level than log2(longer axis of the pixel's footprint / anisotropy of the sampler), whatever bias it is given: a
// surface seen at an angle got little or nothing of the negative bias TAA and the upscalers need (4 : 1 at anisotropy 4, bias -1: level 3 instead of 2),
// and its picture was softer than on other cards. There (CQ_BIAS_BY_AXES, ShaderCompiler) the bias goes into the derivatives. They are turned to the axes of
// the footprint first, which leaves the footprint as it is: derivatives at 45 degrees to it were read 0.4 levels too coarse.
#ifdef CQ_BIAS_BY_AXES
vec4 CQ_BiasedTexture(sampler2D map, vec2 uv, float bias)
{
    if (bias == 0.0)
        return texture(map, uv);
    vec2 dx = dFdx(uv), dy = dFdy(uv), size = vec2(textureSize(map, 0));
    vec2 x = dx * size, y = dy * size;
    float a = 0.5 * (dot(x, x) - dot(y, y)), b = dot(x, y), h = sqrt(a * a + b * b);
    float cos2 = h > 0.0 ? clamp(a / h, -1.0, 1.0) : 1.0;
    float c = sqrt(0.5 + 0.5 * cos2), s = sqrt(0.5 - 0.5 * cos2);
    s = b < 0.0 ? -s : s;
    float k = exp2(bias);
    return textureGrad(map, uv, (dx * c + dy * s) * k, (dy * c - dx * s) * k);
}
#else
#define CQ_BiasedTexture(map, uv, bias) texture(map, uv, bias)
#endif
