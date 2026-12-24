uniform mat4 u_InvViewProjection;
out vec3 v_Near;
out vec3 v_Mid;

vec3 Unproject(vec2 ndc, float z)
{
    vec4 p = u_InvViewProjection * vec4(ndc, z, 1.0);
    return p.xyz / p.w;
}

void main()
{
    vec2 pos = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    // The far plane (z=+1) is not used: on a 100 km far plane w is the difference of two large
    // numbers and gives ~4 % error -> the ray moves every frame, the axis lines flicker. The z=0
    // point is well conditioned.
    v_Near = Unproject(pos, -1.0);
    v_Mid = Unproject(pos, 0.0);
    gl_Position = vec4(pos, 0.0, 1.0);
}
