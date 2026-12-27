#include "PathTracer.h"
#include "Renderer/SceneDepth.h"
#include "Renderer/LostFrames.h"
#include "Renderer/RayTracing/RayTracingScene.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>

// The shared scene / BVH / lights / sky: Renderer/RayTracing/RayTracingScene
namespace Conqueror
{
    namespace
    {
        const char* kPathTraceMain = R"(
layout(rgba32f, binding = 0) uniform image2D u_Accum;
layout(rgba16f, binding = 1) uniform writeonly image2D u_Target;
layout(rgba32f, binding = 2) uniform image2D u_AlbedoAccum;   // the albedo of the primary hit (the denoiser separates the lighting from it)
layout(rgba16f, binding = 3) uniform writeonly image2D u_PrimaryNormal;   // 315: this sample's primary hit normal (the denoiser guide)
uniform mat4 u_InvViewProj;
uniform ivec2 u_Size;
uniform uint u_Frame;
uniform uint u_Seed;            // 315: the frame of the random sequence (when the accumulation is carried by reprojection u_Frame may repeat)
uniform int u_ResolveOnly;      // 1: no sample added, only the accumulated mean is written into the target
uniform int u_MaxBounces;
uniform float u_MaxPathIntensity;

void main()
{
    ivec2 px = ivec2(gl_GlobalInvocationID.xy);
    if (px.x >= u_Size.x || px.y >= u_Size.y) return;
    if (u_ResolveOnly == 1)
    {
        vec4 acc = imageLoad(u_Accum, px);
        imageStore(u_Target, px, vec4(acc.rgb / max(acc.w, 1.0), 1.0));
        return;
    }
    s_Seed = (uint(px.x) * 1973u + uint(px.y) * 9277u + u_Seed * 26699u) | 1u;
    for (int k = 0; k < 4; ++k) rnd();
    vec2 uv = (vec2(px) + vec2(rnd(), rnd())) / vec2(u_Size) * 2.0 - 1.0;
    vec4 a = u_InvViewProj * vec4(uv, -1.0, 1.0), b = u_InvViewProj * vec4(uv, 1.0, 1.0);
    vec3 o = a.xyz / a.w;
    vec3 d = normalize(b.xyz / b.w - o);
    // primary: what the camera sees (sky, emission, the first surface's direct light); radiance: indirect (limited with Max Path
    // Intensity)
    vec3 primary = vec3(0.0), radiance = vec3(0.0), throughput = vec3(1.0);
    vec3 albedo0 = vec3(1.0);   // sky: 1 (the separation has no effect)
    for (int bounce = 0; bounce <= u_MaxBounces; ++bounce)
    {
        float t; vec2 bc;
        int ti = trace(o, d, 1e30, t, bc, false);
        if (ti < 0)
        {
            if (bounce == 0)
            {
                primary += background(d);
                imageStore(u_PrimaryNormal, px, vec4(0.0));
            }
            else radiance += throughput * ambient(d);
            break;
        }
        // Hit (the two-level BVH: the normal with the instance's world matrix); the normals face the ray. At the primary hit the
        // material's texture is sampled (315: checkered floor / wall textures as in the raw image), on bounces the texture's
        // mean
        g_TexDetail = bounce == 0;
        Hit hit = hitInfo(ti, o, d, t, bc);
        Mat m = hit.M;
        vec3 p = hit.P;
        vec3 n = hit.N;
        vec3 ng = hit.Ng;
        vec3 v = -d;
        vec3 po = p + ng * 1e-3;
        vec3 here = throughput * (m.Emission.rgb + directLight(p, po, n, v, m));
        if (bounce == 0)
        {
            albedo0 = max(m.Albedo.rgb, vec3(0.03));
            imageStore(u_PrimaryNormal, px, vec4(n, 1.0));
        }
        if (bounce == 0) primary += here;
        else radiance += here;
        if (bounce == u_MaxBounces) break;
        // The next direction: reflection (GGX sampling) or diffuse (cosine)
        vec3 f0 = mix(vec3(0.04), m.Albedo.rgb, m.Params.x);
        float specP = clamp(mix(0.15, 1.0, m.Params.x) * (1.0 - m.Params.y * 0.5), 0.05, 0.95);
        vec3 up = abs(n.y) < 0.999 ? vec3(0, 1, 0) : vec3(1, 0, 0);
        vec3 tx = normalize(cross(up, n)), ty = cross(n, tx);
        vec3 nd;
        if (rnd() < specP)
        {
            float a2 = max(m.Params.y * m.Params.y, 0.002);
            float r1 = rnd(), r2 = rnd();
            float phi = 2.0 * PI * r1;
            float ct = sqrt((1.0 - r2) / (1.0 + (a2 * a2 - 1.0) * r2));
            float st = sqrt(max(1.0 - ct * ct, 0.0));
            vec3 h = normalize(tx * (cos(phi) * st) + ty * (sin(phi) * st) + n * ct);
            nd = reflect(-v, h);
            float NdotL = dot(n, nd), NdotV = max(dot(n, v), 1e-4), NdotH = max(dot(n, h), 1e-4), VdotH = max(dot(v, h), 1e-4);
            if (NdotL <= 0.0 || dot(nd, ng) <= 0.0) break;
            // The weight in GGX (D) sampling: F * G * VdotH / (NdotV * NdotH)
            throughput *= F_Schlick(VdotH, f0) * G1(NdotV, a2) * G1(NdotL, a2) * VdotH / (NdotV * NdotH) / specP;
        }
        else
        {
            float r1 = rnd(), r2 = rnd();
            float phi = 2.0 * PI * r1, sr = sqrt(r2);
            nd = normalize(tx * (cos(phi) * sr) + ty * (sin(phi) * sr) + n * sqrt(max(1.0 - r2, 0.0)));
            if (dot(nd, ng) <= 0.0) break;
            vec3 F = F_Schlick(max(dot(n, v), 0.0), f0);
            throughput *= (1.0 - F) * (1.0 - m.Params.x) * m.Albedo.rgb / (1.0 - specP);
        }
        // Russian roulette
        if (bounce >= 2)
        {
            float q = clamp(max(throughput.r, max(throughput.g, throughput.b)), 0.05, 0.95);
            if (rnd() > q) break;
            throughput /= q;
        }
        o = po;
        d = nd;
    }
    // The single-sample flares of the indirect light (fireflies) are limited keeping the hue (Unreal Max Path
    // Intensity)
    float peak = max(radiance.r, max(radiance.g, radiance.b));
    if (peak > u_MaxPathIntensity) radiance *= u_MaxPathIntensity / peak;
    vec4 acc = (u_Frame == 0u) ? vec4(0.0) : imageLoad(u_Accum, px);
    acc += vec4(primary + radiance, 1.0);
    imageStore(u_Accum, px, acc);
    vec4 albAcc = (u_Frame == 0u) ? vec4(0.0) : imageLoad(u_AlbedoAccum, px);
    imageStore(u_AlbedoAccum, px, albAcc + vec4(albedo0, 1.0));
    imageStore(u_Target, px, vec4(acc.rgb / acc.w, 1.0));
}
)";

        // 299: an edge-preserving à-trous wavelet filter (Dammertz 2010 / the SVGF spatial pass): a 5x5 B3 kernel, steps 1, 2, 4, 8 ...
        // Edge stopping: the weight drops if the neighbour's depth is far from the pixel's depth plane (predicted with the gradient) (another surface) and the brightness
        // difference exceeds the local noise level (the 5x5 luminance variance on the same surface, filtered with the passes): a flat bright
        // surface (an emissive strip) does not spread onto a noisy dark floor
        const char* kDenoiseMain = R"(
layout(rgba16f, binding = 0) uniform readonly image2D u_DnIn;
layout(rgba16f, binding = 1) uniform writeonly image2D u_DnOut;
layout(rgba32f, binding = 2) uniform readonly image2D u_DnAlbedo;   // the accumulated albedo of the primary hit (a: sample count)
layout(rgba16f, binding = 3) uniform readonly image2D u_DnNormal;   // 315: the primary hit normal (a = 0: sky)
uniform sampler2D u_DnDepth;
uniform int u_DnReversed;  // SceneDepth: 1 at the near plane
uniform ivec2 u_DnSize;
uniform int u_DnStep;
uniform int u_DnMode;      // 0: the variance pre-pass (rgb + the luminance variance into a), 1: a filter pass
uniform int u_DnLast;      // the last pass: a = 1
uniform float u_DnNear;
uniform float u_DnFar;
float DnLinear(ivec2 p)
{
    float d = texelFetch(u_DnDepth, clamp(p, ivec2(0), u_DnSize - 1), 0).r;
    if (u_DnReversed == 1) d = 1.0 - d;
    float z = d * 2.0 - 1.0;
    return 2.0 * u_DnNear * u_DnFar / max(u_DnFar + u_DnNear - z * (u_DnFar - u_DnNear), 1e-6);
}
float DnLum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
// 315: albedo demodulation (SVGF, OIDN's albedo guide, like Unreal's denoisers): only the lighting (colour / albedo) is filtered, and
// in the last pass it is multiplied by the pixel's own albedo. It used to be filtered together with the colour texture: with few
// samples (while moving) the floor and wall tiles were wiped out and the image looked blotchy
vec3 DnAlb(ivec2 q)
{
    vec4 a = imageLoad(u_DnAlbedo, clamp(q, ivec2(0), u_DnSize - 1));
    return a.w > 0.5 ? max(a.rgb / a.w, vec3(0.03)) : vec3(1.0);
}
void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= u_DnSize.x || p.y >= u_DnSize.y) return;
    vec4 cp = imageLoad(u_DnIn, p);
    if (u_DnMode == 0)
        cp.rgb /= DnAlb(p);
    float zp = DnLinear(p);
    float gx = 0.5 * (DnLinear(p + ivec2(1, 0)) - DnLinear(p - ivec2(1, 0)));
    float gy = 0.5 * (DnLinear(p + ivec2(0, 1)) - DnLinear(p - ivec2(0, 1)));
    float lp = DnLum(cp.rgb);
    vec4 np = imageLoad(u_DnNormal, p);
    const float k[3] = float[](0.375, 0.25, 0.0625);
    if (u_DnMode == 0)
    {
        // The luminance variance in the 5x5 neighbourhood on the same surface (the noise level)
        float m1 = 0.0, m2 = 0.0, ws = 0.0;
        for (int y = -2; y <= 2; ++y)
            for (int x = -2; x <= 2; ++x)
            {
                ivec2 q = clamp(p + ivec2(x, y), ivec2(0), u_DnSize - 1);
                float expected = zp + gx * float(x) + gy * float(y);
                float w = abs(DnLinear(q) - expected) < 0.02 * zp + 1e-3 ? 1.0 : 0.0;
                float l = DnLum(imageLoad(u_DnIn, q).rgb / DnAlb(q));
                m1 += l * w; m2 += l * l * w; ws += w;
            }
        m1 /= max(ws, 1.0); m2 /= max(ws, 1.0);
        imageStore(u_DnOut, p, vec4(cp.rgb, max(m2 - m1 * m1, 0.0)));
        return;
    }
    float sigma = 4.0 * sqrt(max(cp.a, 0.0)) + 1e-3;
    vec3 sum = vec3(0.0);
    float wsum = 0.0, vsum = 0.0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 o = ivec2(x, y) * u_DnStep;
            ivec2 q = clamp(p + o, ivec2(0), u_DnSize - 1);
            vec4 cq = imageLoad(u_DnIn, q);
            float expected = zp + gx * float(o.x) + gy * float(o.y);
            float wz = exp(-abs(DnLinear(q) - expected) / (0.01 * zp + 0.002 * float(u_DnStep) * zp + 1e-4));
            float wl = exp(-abs(lp - DnLum(cq.rgb)) / sigma);
            // 315: the normal guide (SVGF): a distant stair's tread and riser did not separate in the depth plane (the step height smaller
            // than 1 % of the distance), and in a single sample the brightness difference was lost in the noise too: the stairs blurred and
            // vanished while moving
            vec4 nq = imageLoad(u_DnNormal, q);
            float wn = (np.a > 0.5 && nq.a > 0.5) ? pow(clamp(dot(np.xyz, nq.xyz), 0.0, 1.0), 64.0) : 1.0;
            float w = k[abs(x)] * k[abs(y)] * wz * wl * wn;
            sum += cq.rgb * w;
            vsum += w * w * cq.a;
            wsum += w;
        }
    wsum = max(wsum, 1e-6);
    vec3 outc = sum / wsum;
    if (u_DnLast == 1)
        outc *= DnAlb(p);
    imageStore(u_DnOut, p, vec4(outc, u_DnLast == 1 ? 1.0 : vsum / (wsum * wsum)));
}
)";

        // 315: while moving the accumulation does not start over, the previous frame's accumulation is carried into the new view (the temporal
        // accumulation of real-time path tracing: SVGF / NVIDIA ReLAX / Unreal Lumen's reprojection). The pixel is projected from the depth to
        // the world and from there to the previous camera; of the previous frame's 4 neighbouring texels, those whose depth (view distance)
        // matches are taken with bilinear weights, and the sample count is limited by u_RpCap (so new light / an uncovered area settles
        // quickly). If no texel matches (an uncovered area) the pixel starts empty. When the camera moved, a single sample + the denoiser used
        // to remain every frame: the image was blotchy / blurry, the distant stairs were wiped out (the user's 620)
        const char* kReprojectMain = R"(
layout(rgba32f, binding = 0) uniform writeonly image2D u_RpAccum;
layout(rgba32f, binding = 1) uniform writeonly image2D u_RpAlbedo;
layout(rgba32f, binding = 2) uniform readonly image2D u_RpPrevAccum;
layout(rgba32f, binding = 3) uniform readonly image2D u_RpPrevAlbedo;
layout(r32f, binding = 4) uniform readonly image2D u_RpPrevW;
layout(r32f, binding = 5) uniform writeonly image2D u_RpCurW;
uniform sampler2D u_RpDepth;
uniform int u_RpReversed;   // SceneDepth: 1 at the near plane
uniform mat4 u_RpInvViewProj;
uniform mat4 u_RpViewProj;
uniform mat4 u_RpPrevViewProj;
uniform ivec2 u_RpSize;
uniform float u_RpCap;
uniform int u_RpWOnly;      // 1: only this frame's view distance is written (the accumulation is not carried)
void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= u_RpSize.x || p.y >= u_RpSize.y) return;
    float d = texelFetch(u_RpDepth, p, 0).r;
    if (u_RpReversed == 1) d = 1.0 - d;
    vec2 uv = (vec2(p) + 0.5) / vec2(u_RpSize);
    vec4 wp = u_RpInvViewProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    wp /= wp.w;
    float curW = d >= 1.0 ? 0.0 : (u_RpViewProj * wp).w;
    imageStore(u_RpCurW, p, vec4(curW));
    if (u_RpWOnly == 1)
        return;
    vec4 outAcc = vec4(0.0), outAlb = vec4(0.0);
    if (d < 1.0)
    {
        vec4 pc = u_RpPrevViewProj * wp;
        if (pc.w > 1e-4)
        {
            vec2 pp = (pc.xy / pc.w * 0.5 + 0.5) * vec2(u_RpSize) - 0.5;
            ivec2 b = ivec2(floor(pp));
            vec2 f = pp - vec2(b);
            // Catmull-Rom (4x4): the accumulation resampled every frame got a little blurrier every frame with a bilinear filter
            // (like TAA's history). The weight of a texel whose depth does not match is zero; if the valid weight is small it falls
            // back to bilinear
            vec4 wx = vec4(((-0.5 * f.x + 1.0) * f.x - 0.5) * f.x, (1.5 * f.x - 2.5) * f.x * f.x + 1.0, ((-1.5 * f.x + 2.0) * f.x + 0.5) * f.x, (0.5 * f.x - 0.5) * f.x * f.x);
            vec4 wy = vec4(((-0.5 * f.y + 1.0) * f.y - 0.5) * f.y, (1.5 * f.y - 2.5) * f.y * f.y + 1.0, ((-1.5 * f.y + 2.0) * f.y + 0.5) * f.y, (0.5 * f.y - 0.5) * f.y * f.y);
            vec3 mean = vec3(0.0), alb = vec3(0.0);
            vec3 meanB = vec3(0.0), albB = vec3(0.0);
            float ws = 0.0, wsB = 0.0, count = 0.0;
            vec3 lo = vec3(1e30), hi = vec3(0.0);
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i)
                {
                    ivec2 t = b + ivec2(i - 1, j - 1);
                    if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, u_RpSize)))
                        continue;
                    float tw = imageLoad(u_RpPrevW, t).r;
                    if (tw <= 0.0 || abs(tw - pc.w) > 0.02 * pc.w + 0.02)
                        continue;
                    vec4 a = imageLoad(u_RpPrevAccum, t);
                    vec4 al = imageLoad(u_RpPrevAlbedo, t);
                    if (a.w < 0.5 || al.w < 0.5)
                        continue;
                    vec3 c = a.rgb / a.w, ca = al.rgb / al.w;
                    float w = wx[i] * wy[j];
                    mean += c * w;
                    alb += ca * w;
                    ws += w;
                    if (i >= 1 && i <= 2 && j >= 1 && j <= 2)
                    {
                        float wb = (i == 2 ? f.x : 1.0 - f.x) * (j == 2 ? f.y : 1.0 - f.y);
                        meanB += c * wb;
                        albB += ca * wb;
                        count += a.w * wb;
                        wsB += wb;
                        lo = min(lo, c);
                        hi = max(hi, c);
                    }
                }
            if (wsB > 0.25)
            {
                // So Catmull-Rom's negative lobes do not ring: the result is clipped to the inner
                // 2x2's range
                vec3 m = ws > 0.5 ? clamp(mean / ws, lo, hi) : meanB / wsB;
                vec3 ma = ws > 0.5 ? max(alb / ws, vec3(0.0)) : albB / wsB;
                float n = min(count / wsB, u_RpCap);
                outAcc = vec4(m * n, n);
                outAlb = vec4(ma * n, n);
            }
        }
    }
    imageStore(u_RpAccum, p, outAcc);
    imageStore(u_RpAlbedo, p, outAlb);
}
)";

        struct State
        {
            GLuint Program = 0;
            bool ProgramTried = false;
            GLuint Accum = 0;
            GLuint AlbedoAccum = 0;     // 315: the albedo of the primary hit (the denoiser's albedo demodulation)
            GLuint DenoiseProgram = 0;
            bool DenoiseTried = false;
            GLuint DenoiseTemp[2] = { 0, 0 };
            int DenoiseW = 0, DenoiseH = 0;
            int AccumW = 0, AccumH = 0;
            uint64_t GeometryVersion = 0, LightHash = 0;
            glm::mat4 LastViewProj{ 0.0f };
            uint32_t Frame = 0;
            int LastBounces = -1;
            float LastIntensity = -1.0f;
            // 315: temporal accumulation while moving (reprojection)
            GLuint PrimaryNormal = 0;           // the primary hit normal (the denoiser guide)
            GLuint PrevAccum = 0, PrevAlbedo = 0;
            GLuint ViewW[2] = { 0, 0 };          // the per-pixel view distance of the frame the accumulation belongs to (0: sky)
            int WIndex = 0;
            bool WValid = false;
            GLuint ReprojectProgram = 0;
            bool ReprojectTried = false;
            uint32_t Seed = 0;                   // random sequence (increases with every sample)
            bool Reprojected = false;            // the accumulation was carried this frame (moving)
        };
        constexpr float kReprojectCap = 12.0f;   // the maximum sample count of the carried accumulation (so new light / an uncovered area settles quickly)
        State& S() { static auto& s = *new State(); return s; }
        PathTracer::Settings s_Settings;
    }

    namespace PathTracer
    {
        Settings& GetSettings() { return s_Settings; }
        void Reset() { S().Frame = 0; }
        int GetSampleCount() { return (int)S().Frame; }
        int GetTriangleCount() { return RayTracingScene::GetStats().Triangles; }

        // 299: the noise of a low-sample result is removed (target in place). The pass count drops with the sample count: 1-2
        // samples 4 passes (steps 1..8, ~30 pixels of reach), 3-8: 3, 9-32: 2, 33-128: 1, none after that
        void Denoise(uint32_t target, uint32_t depth, int tw, int th, const RenderCamera& cam)
        {
            State& s = S();
            const int spp = (int)s.Frame;
            int passes = spp <= 2 ? 4 : spp <= 8 ? 3 : spp <= 32 ? 2 : spp <= 128 ? 1 : 0;
            // While moving the accumulation is carried (~24 samples in most pixels), newly uncovered pixels start with a single sample:
            // the filter at least 2 passes
            if (s.Reprojected)
                passes = std::max(passes, 2);
            if (!passes || !depth || cam.Orthographic)
                return;
            if (!s.DenoiseTried)
            {
                s.DenoiseTried = true;
                s.DenoiseProgram = RayTracingScene::CompileCompute("Path Tracer Denoise", "layout(local_size_x = 8, local_size_y = 8) in;", kDenoiseMain);
            }
            if (!s.DenoiseProgram)
                return;
            if (!s.DenoiseTemp[0] || s.DenoiseW != tw || s.DenoiseH != th)
            {
                if (s.DenoiseTemp[0])
                    glDeleteTextures(2, s.DenoiseTemp);
                glCreateTextures(GL_TEXTURE_2D, 2, s.DenoiseTemp);
                glTextureStorage2D(s.DenoiseTemp[0], 1, GL_RGBA16F, tw, th);
                glTextureStorage2D(s.DenoiseTemp[1], 1, GL_RGBA16F, tw, th);
                s.DenoiseW = tw;
                s.DenoiseH = th;
            }
            glUseProgram(s.DenoiseProgram);
            auto U = [&](const char* n) { return glGetUniformLocation(s.DenoiseProgram, n); };
            glUniform2i(U("u_DnSize"), tw, th);
            glUniform1f(U("u_DnNear"), cam.NearClip);
            glUniform1f(U("u_DnFar"), cam.FarClip);
            glUniform1i(U("u_DnDepth"), 0);
            glUniform1i(U("u_DnReversed"), SceneDepth::Reversed() ? 1 : 0);
            glBindTextureUnit(0, depth);
            glBindImageTexture(2, s.AlbedoAccum, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
            glBindImageTexture(3, s.PrimaryNormal, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA16F);
            const GLuint groupsX = ((uint32_t)tw + 7) / 8, groupsY = ((uint32_t)th + 7) / 8;
            // The variance pre-pass (target -> temp 0), then the filter passes between the temporary buffers (the variance is
            // filtered too, as in SVGF)
            uint32_t src = target;
            for (int i = -1; i < passes; ++i)
            {
                const uint32_t dst = s.DenoiseTemp[(i + 1) & 1];
                glUniform1i(U("u_DnMode"), i < 0 ? 0 : 1);
                glUniform1i(U("u_DnLast"), i == passes - 1 ? 1 : 0);
                glUniform1i(U("u_DnStep"), i < 0 ? 1 : 1 << i);
                glBindImageTexture(0, src, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA16F);
                glBindImageTexture(1, dst, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
                glDispatchCompute(groupsX, groupsY, 1);
                glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
                src = dst;
            }
            glCopyImageSubData(src, GL_TEXTURE_2D, 0, 0, 0, 0, target, GL_TEXTURE_2D, 0, 0, 0, 0, tw, th, 1);
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
            glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA16F);
            glBindImageTexture(1, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            glBindImageTexture(2, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
            glBindImageTexture(3, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA16F);
            glBindTextureUnit(0, 0);
        }

        // 315: the view distance (u_RpWOnly) or carrying the accumulation from the previous frame
        bool Reproject(uint32_t depth, int tw, int th, const glm::mat4& vp, const glm::mat4& prevVP, bool wOnly)
        {
            State& s = S();
            if (!s.ReprojectTried)
            {
                s.ReprojectTried = true;
                s.ReprojectProgram = RayTracingScene::CompileCompute("Path Tracer Reproject", "layout(local_size_x = 8, local_size_y = 8) in;", kReprojectMain);
            }
            if (!s.ReprojectProgram || !depth)
                return false;
            if (!wOnly)
            {
                glCopyImageSubData(s.Accum, GL_TEXTURE_2D, 0, 0, 0, 0, s.PrevAccum, GL_TEXTURE_2D, 0, 0, 0, 0, tw, th, 1);
                glCopyImageSubData(s.AlbedoAccum, GL_TEXTURE_2D, 0, 0, 0, 0, s.PrevAlbedo, GL_TEXTURE_2D, 0, 0, 0, 0, tw, th, 1);
                glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
            }
            glUseProgram(s.ReprojectProgram);
            auto U = [&](const char* n) { return glGetUniformLocation(s.ReprojectProgram, n); };
            const glm::mat4 inv = glm::inverse(vp);
            glUniformMatrix4fv(U("u_RpInvViewProj"), 1, GL_FALSE, &inv[0][0]);
            glUniformMatrix4fv(U("u_RpViewProj"), 1, GL_FALSE, &vp[0][0]);
            glUniformMatrix4fv(U("u_RpPrevViewProj"), 1, GL_FALSE, &prevVP[0][0]);
            glUniform2i(U("u_RpSize"), tw, th);
            glUniform1f(U("u_RpCap"), kReprojectCap);
            glUniform1i(U("u_RpWOnly"), wOnly ? 1 : 0);
            glUniform1i(U("u_RpDepth"), 0);
            glUniform1i(U("u_RpReversed"), SceneDepth::Reversed() ? 1 : 0);
            glBindTextureUnit(0, depth);
            const int prevW = s.WIndex, curW = wOnly ? s.WIndex : 1 - s.WIndex;
            glBindImageTexture(0, s.Accum, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);
            glBindImageTexture(1, s.AlbedoAccum, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);
            glBindImageTexture(2, s.PrevAccum, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
            glBindImageTexture(3, s.PrevAlbedo, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
            glBindImageTexture(4, s.ViewW[prevW], 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32F);
            glBindImageTexture(5, s.ViewW[curW], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R32F);
            glDispatchCompute(((uint32_t)tw + 7) / 8, ((uint32_t)th + 7) / 8, 1);
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
            for (GLuint b = 0; b < 6; ++b)
                glBindImageTexture(b, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32F);
            glBindTextureUnit(0, 0);
            s.WIndex = curW;
            return true;
        }

        bool Render(Scene& scene, const RenderCamera& cam, uint32_t target, uint32_t depth)
        {
            static uint32_t s_LostFrames = 0;
            if (const uint32_t lost = LostFrames::Count(); lost != s_LostFrames)
            {
                s_LostFrames = lost;
                Reset();
            }
            State& s = S();
            if (!s.ProgramTried)
            {
                s.ProgramTried = true;
                s.Program = RayTracingScene::CompileCompute("Path Tracer", "layout(local_size_x = 8, local_size_y = 8) in;", kPathTraceMain);
            }
            if (!s.Program || !target)
                return false;
            // The target's real size (internal resolution / Render Scale)
            GLint tw = 0, th = 0;
            glGetTextureLevelParameteriv(target, 0, GL_TEXTURE_WIDTH, &tw);
            glGetTextureLevelParameteriv(target, 0, GL_TEXTURE_HEIGHT, &th);
            if (tw <= 0 || th <= 0)
                return false;

            // When the scene changes the BVH is rebuilt and the accumulation starts over
            const RayTracingScene::Stats& stats = RayTracingScene::Update(scene, true, true);
            if (stats.GeometryVersion != s.GeometryVersion)
            {
                s.GeometryVersion = stats.GeometryVersion;
                s.Frame = 0;
            }
            if (!s.Accum || s.AccumW != tw || s.AccumH != th)
            {
                GLuint old[7] = { s.Accum, s.AlbedoAccum, s.PrimaryNormal, s.PrevAccum, s.PrevAlbedo, s.ViewW[0], s.ViewW[1] };
                for (GLuint t : old)
                    if (t) glDeleteTextures(1, &t);
                auto make = [&](GLuint& t, GLenum fmt) { glCreateTextures(GL_TEXTURE_2D, 1, &t); glTextureStorage2D(t, 1, fmt, tw, th); };
                make(s.Accum, GL_RGBA32F);
                make(s.AlbedoAccum, GL_RGBA32F);
                make(s.PrimaryNormal, GL_RGBA16F);
                make(s.PrevAccum, GL_RGBA32F);
                make(s.PrevAlbedo, GL_RGBA32F);
                make(s.ViewW[0], GL_R32F);
                make(s.ViewW[1], GL_R32F);
                s.AccumW = tw;
                s.AccumH = th;
                s.Frame = 0;
                s.WValid = false;
            }
            const glm::mat4 vp = cam.Projection * cam.View;
            s.Reprojected = false;
            if (vp != s.LastViewProj)
            {
                const glm::mat4 prevVP = s.LastViewProj;
                s.LastViewProj = vp;
                // 315: when the camera moves the accumulation is carried into the new view (if there is an accumulation and the
                // previous frame's view distance is known)
                if (s_Settings.TemporalAccumulation && s.Frame > 0 && s.WValid && depth && !cam.Orthographic && Reproject(depth, tw, th, vp, prevVP, false))
                {
                    s.Frame = std::min<uint32_t>(s.Frame, (uint32_t)kReprojectCap);
                    s.Reprojected = true;
                }
                else
                {
                    s.Frame = 0;
                    s.WValid = false;
                }
            }
            if (!s.WValid && depth && !cam.Orthographic)
                s.WValid = Reproject(depth, tw, th, vp, vp, true);
            if (s_Settings.MaxBounces != s.LastBounces || s_Settings.MaxPathIntensity != s.LastIntensity)
            {
                s.LastBounces = s_Settings.MaxBounces;
                s.LastIntensity = s_Settings.MaxPathIntensity;
                s.Frame = 0;
            }

            const uint64_t lightHash = RayTracingScene::Bind(s.Program, 0, 1);
            if (lightHash != s.LightHash)
            {
                s.LightHash = lightHash;
                s.Frame = 0;
            }
            auto U = [&](const char* n) { return glGetUniformLocation(s.Program, n); };
            const glm::mat4 inv = glm::inverse(vp);
            glUniformMatrix4fv(U("u_InvViewProj"), 1, GL_FALSE, &inv[0][0]);
            glUniform2i(U("u_Size"), tw, th);
            // The angle per pixel (texture mip level): vertical field of view / height
            glUniform1f(U("u_PixelAngle"), 2.0f / (std::max(std::abs(cam.Projection[1][1]), 1e-6f) * (float)std::max(th, 1)));
            glUniform1i(U("u_MaxBounces"), std::clamp(s_Settings.MaxBounces, 0, 32));
            glUniform1f(U("u_MaxPathIntensity"), std::max(s_Settings.MaxPathIntensity, 0.01f));
            glBindImageTexture(0, s.Accum, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
            glBindImageTexture(1, target, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            glBindImageTexture(2, s.AlbedoAccum, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
            glBindImageTexture(3, s.PrimaryNormal, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            const GLuint groupsX = ((uint32_t)tw + 7) / 8, groupsY = ((uint32_t)th + 7) / 8;
            const int maxSamples = std::max(1, s_Settings.MaxSamples);
            if ((int)s.Frame >= maxSamples)
            {
                // Converged: no new samples, the target (drawn with raster this frame) is refilled with the accumulated
                // mean
                glUniform1i(U("u_ResolveOnly"), 1);
                glDispatchCompute(groupsX, groupsY, 1);
            }
            else
            {
                glUniform1i(U("u_ResolveOnly"), 0);
                const int spp = std::clamp(s_Settings.SamplesPerFrame, 1, 64);
                for (int k = 0; k < spp && (int)s.Frame < maxSamples; ++k)
                {
                    glUniform1ui(U("u_Frame"), s.Frame);
                    glUniform1ui(U("u_Seed"), ++s.Seed);
                    glDispatchCompute(groupsX, groupsY, 1);
                    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
                    ++s.Frame;
                }
            }
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
            glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
            glBindImageTexture(1, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            glBindImageTexture(2, 0, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
            glBindImageTexture(3, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            Denoise(target, depth, tw, th, cam);
            glUseProgram(0);
            return true;
        }
    }
}
