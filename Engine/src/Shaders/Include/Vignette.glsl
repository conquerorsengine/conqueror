// The vignette of the picture TAAU gets (Composite.cqsh): it belongs to the place on the screen, not to the surface. Needs Include/Common.glsl and u_OutTexel
uniform vec3 u_Vignette = vec3(0.0);        // where it begins and where it is complete (picture heights from the middle), z 1: on
uniform vec3 u_VignetteColor = vec3(0.0);

float VignetteAt(vec2 uv)
{
    return max(1.0 - smoothstep(u_Vignette.x, u_Vignette.y, length((uv - 0.5) * vec2(u_OutTexel.y / u_OutTexel.x, 1.0))), 0.02);
}
