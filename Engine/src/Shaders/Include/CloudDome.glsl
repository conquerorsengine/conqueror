// 360: cloud dome. The clouds accumulate not in screen space but in direction space (longitude x elevation angle): while the camera turns, aims
// or recoils the history is not resampled and not clamped; looking the same way always gives the same cloud (the sky is at infinity, the clouds
// do not depend on the camera's horizontal position). The rows get denser near the horizon (clouds near the horizon are squeezed vertically on
// screen): elevation = min + range x (0.3 t + 0.7 t²)
const float kCloudDomeMinElev = -0.035;
const float kCloudDomeRange = 1.5707963 + 0.035;

vec3 CloudDomeDir(vec2 uv)
{
    float phi = (uv.x - 0.5) * 6.2831853;
    float t = uv.y;
    float elev = kCloudDomeMinElev + kCloudDomeRange * (0.3 * t + 0.7 * t * t);
    float c = cos(elev);
    return vec3(sin(phi) * c, sin(elev), -cos(phi) * c);
}

vec2 CloudDomeUV(vec3 d)
{
    float phi = atan(d.x, -d.z);
    float elev = asin(clamp(d.y, -1.0, 1.0));
    float s = clamp((elev - kCloudDomeMinElev) / kCloudDomeRange, 0.0, 1.0);
    float t = (-0.3 + sqrt(0.09 + 2.8 * s)) / 1.4;
    return vec2(phi / 6.2831853 + 0.5, t);
}
