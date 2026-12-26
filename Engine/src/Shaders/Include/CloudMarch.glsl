// Ray marching of the volumetric clouds (Clouds.cqsh: screen space, CloudDome.cqsh: the 360 cloud dome). Common.glsl and FrameData.glsl are
// included first
uniform sampler2D u_Noise;   // a 64³ volume, a 2D atlas with 8x8 tiles (CloudNoise.cqsh)

// A sample from the tileable volume: two neighbouring layers (tiles) sampled bilinearly and blended
// in z
vec4 SampleNoise(vec3 p)
{
    const float kSize = 64.0, kTile = 66.0, kAtlas = 528.0;
    p = fract(p);
    float z = p.z * kSize - 0.5;
    float s0 = floor(z);
    float f = z - s0;
    s0 = mod(s0, kSize);
    float s1 = mod(s0 + 1.0, kSize);
    vec2 inTile = (p.xy * kSize + 1.0) / kAtlas;
    vec2 t0 = vec2(mod(s0, 8.0), floor(s0 / 8.0)) * kTile / kAtlas;
    vec2 t1 = vec2(mod(s1, 8.0), floor(s1 / 8.0)) * kTile / kAtlas;
    return mix(textureLod(u_Noise, t0 + inTile, 0.0), textureLod(u_Noise, t1 + inTile, 0.0), f);
}
// SampleNoise(p).r with one read instead of two: a texel holds the value of this layer and of the next one
uniform sampler2D u_Shape;
float SampleShape(vec3 p)
{
    const float kSize = 64.0, kTile = 66.0, kAtlas = 528.0;
    p = fract(p);
    float z = p.z * kSize - 0.5;
    float s0 = floor(z);
    float f = z - s0;
    s0 = mod(s0, kSize);
    vec2 inTile = (p.xy * kSize + 1.0) / kAtlas;
    vec2 pair = textureLod(u_Shape, vec2(mod(s0, 8.0), floor(s0 / 8.0)) * kTile / kAtlas + inTile, 0.0).rg;
    return mix(pair.x, pair.y, f);
}
uniform float u_Coverage = 0.45;
uniform float u_Density = 1.0;
uniform float u_Bottom = 1500.0;
uniform float u_Thickness = 1800.0;
uniform float u_Scale = 1.0;
uniform vec2 u_Wind = vec2(0.0);      // accumulated wind offset (m)
uniform vec3 u_CloudColor = vec3(1.0);
uniform float u_Time = 0.0;

const float kPlanetRadius = 6360e3;

vec2 RaySphere(vec3 ro, vec3 rd, float radius)
{
    float b = dot(ro, rd);
    float c = dot(ro, ro) - radius * radius;
    float h = b * b - c;
    if (h < 0.0)
        return vec2(1.0, -1.0);
    h = sqrt(h);
    return vec2(-b - h, -b + h);
}

float Remap(float v, float a, float b, float c, float d) { return c + (v - a) / max(b - a, 1e-5) * (d - c); }

float HeightFraction(vec3 p)
{
    return clamp((length(p) - kPlanetRadius - u_Bottom) / max(u_Thickness, 1.0), 0.0, 1.0);
}

// Height profile: a soft start at the bottom, rounding off at the top (cumulus)
float CloudProfile(float h) { return smoothstep(0.0, 0.12, h) * smoothstep(1.0, 0.55, h); }

// The place in the noise volume, in metres
vec3 CloudPlace(vec3 p)
{
    vec3 q = p - vec3(0.0, kPlanetRadius, 0.0);
    q.xz += u_Wind;
    return q;
}

float CloudNoiseScale() { return 1.0 / (9000.0 / max(u_Scale, 0.05)); }

// Coverage: low-frequency weather (from the same texture, at a large scale)
float CloudWeather(vec3 q, float baseScale) { return SampleShape(vec3(q.xz * baseScale * 0.18, 0.37)); }

// The cloud before the detail, 0 or less: none
float CloudBase(float shape, float profile, float weather)
{
    float coverage = clamp(u_Coverage * mix(0.75, 1.25, weather), 0.0, 1.0);
    return Remap(shape * profile, 1.0 - coverage, 1.0, 0.0, 1.0);
}

// The detail eats into the edges
float CloudErode(float base, float h, vec4 d)
{
    float erosion = d.g * 0.625 + d.b * 0.25 + d.a * 0.125;
    erosion = mix(erosion, 1.0 - erosion, clamp(h * 4.0, 0.0, 1.0));
    return Remap(base, erosion * 0.35, 1.0, 0.0, 1.0);
}

float CloudDensity(vec3 p)
{
    float h = HeightFraction(p), profile = CloudProfile(h);
    // The noise and the weather are at most 1: where the profile alone does not get above 1 - coverage even with the most weather there is no cloud, and
    // nothing is read (the bottom and the top of the layer)
    if (profile <= 1.0 - clamp(u_Coverage * 1.25, 0.0, 1.0) - 1e-5)
        return 0.0;
    vec3 q = CloudPlace(p);
    float baseScale = CloudNoiseScale();
    float base = CloudBase(SampleShape(q * baseScale), profile, CloudWeather(q, baseScale));
    if (base <= 0.0)
        return 0.0;
    return max(CloudErode(base, h, SampleNoise(q * baseScale * 5.0 + vec3(u_Time * 0.002))), 0.0) * u_Density;
}

// The cloud between a point and the sun: 6 steps, growing, the first three with the detail. Three points are read together: one after another the rays
// mostly wait for their reads, all six together take so many registers that half as many rays run at the same time (0.95 and 0.78 against 0.71 ms)
float CloudTowardSun(vec3 p, vec3 L)
{
    float baseScale = CloudNoiseScale(), optical = 0.0, lstep = u_Thickness / 12.0;
    float len[3], height[3], base[3];
    vec3 place[3];
    for (int part = 0; part < 2; ++part)
    {
        for (int j = 0; j < 3; ++j)
        {
            vec3 lp = p + L * lstep * (float(part * 3 + j) + 0.5);
            len[j] = lstep;
            height[j] = HeightFraction(lp);
            place[j] = CloudPlace(lp);
            lstep *= 1.3;
        }
        for (int j = 0; j < 3; ++j)
            base[j] = CloudBase(SampleShape(place[j] * baseScale), CloudProfile(height[j]), CloudWeather(place[j], baseScale));
        if (part == 0 && max(base[0], max(base[1], base[2])) > 0.0)
        {
            vec4 detail[3];
            for (int j = 0; j < 3; ++j)
                detail[j] = SampleNoise(place[j] * baseScale * 5.0 + vec3(u_Time * 0.002));
            for (int j = 0; j < 3; ++j)
                base[j] = base[j] > 0.0 ? CloudErode(base[j], height[j], detail[j]) : 0.0;
        }
        for (int j = 0; j < 3; ++j)
            optical += max(base[j], 0.0) * u_Density * len[j];
    }
    return optical;
}

float PhaseHG(float c, float g)
{
    float g2 = g * g;
    return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * c, 1e-4), 1.5));
}


// The clouds in one direction (ray marching): rgb in-scattering, a transmittance. camHeight: the camera's height (m);
// jitter 0..1
vec4 MarchClouds(vec3 dir, float jitter, float camHeight)
{
    if (dir.y < -0.02)
        return vec4(0.0, 0.0, 0.0, 1.0);
    vec3 origin = vec3(0.0, kPlanetRadius + max(camHeight, 0.0) + 1.0, 0.0);
    vec2 inner = RaySphere(origin, dir, kPlanetRadius + u_Bottom);
    vec2 outer = RaySphere(origin, dir, kPlanetRadius + u_Bottom + u_Thickness);
    float tStart = max(inner.y, 0.0);
    float tEnd = outer.y;
    if (tEnd <= tStart)
        return vec4(0.0, 0.0, 0.0, 1.0);
    tEnd = min(tEnd, tStart + 40000.0);

    const int kSteps = 56;
    float ds = (tEnd - tStart) / float(kSteps);

    vec3 L = CQ_Frame.SunDirection.w > 0.5 ? -normalize(CQ_Frame.SunDirection.xyz) : vec3(0.0, 1.0, 0.0);
    vec3 sun = CQ_Frame.SunDirection.w > 0.5 ? CQ_Frame.SunColor.rgb : vec3(0.0);
    float sunHeight = clamp(L.y * 4.0 + 0.3, 0.0, 1.0);
    float cosTheta = dot(dir, L);
    float phase = mix(PhaseHG(cosTheta, 0.8), PhaseHG(cosTheta, -0.3), 0.3) * 4.0 * PI;
    vec3 skyUp = max(CQ_Frame.IrradianceSH[0].rgb * 0.282095 + CQ_Frame.IrradianceSH[1].rgb * 0.488603, vec3(0.0));
    if (CQ_Frame.AmbientParams.y == 0)
        skyUp = CQ_Frame.AmbientSkyColor.rgb;

    vec3 scattered = vec3(0.0);
    float transmittance = 1.0;
    const float kSigma = 0.04;          // extinction for density 1 (1/m), the cloud's opacity
    for (int i = 0; i < kSteps; ++i)
    {
        vec3 p = origin + dir * (tStart + (float(i) + jitter) * ds);
        float density = CloudDensity(p);
        if (density <= 1e-4)
            continue;
        float lightOptical = CloudTowardSun(p, L);
        float beer = exp(-lightOptical * kSigma * 0.5);
        float powder = 1.0 - exp(-density * kSigma * ds * 2.0);
        float h = HeightFraction(p);
        vec3 lightColor = sun * beer * mix(1.0, powder * 2.0, 0.35) * phase * sunHeight * 1.6
                        + skyUp * mix(0.5, 1.2, h) * 1.4;
        float stepT = exp(-density * kSigma * ds);
        vec3 S = lightColor * u_CloudColor;
        scattered += transmittance * (S - S * stepT);
        transmittance *= stepT;
        if (transmittance < 0.01)
            break;
    }
    // Atmospheric fade toward the horizon (far clouds blend into the sky)
    float fade = exp(-tStart / 28000.0) * smoothstep(-0.02, 0.06, dir.y);
    scattered *= fade;
    transmittance = mix(1.0, transmittance, fade);
    return vec4(scattered, transmittance);
}
