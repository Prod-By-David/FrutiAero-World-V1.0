uniform vec3 uSkyRight;  // camera basis; right/up are pre-scaled by tan(fov/2)
uniform vec3 uSkyUp;
uniform vec3 uSkyFwd;

#ifdef VERTEX
out vec2 vNdc;
void main() {
    vec2 uv = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vNdc = uv * 2.0 - 1.0;
    gl_Position = vec4(vNdc, 0.0, 1.0);
}
#endif

#ifdef FRAGMENT
in vec2 vNdc;
out vec4 fragColor;
void main() {
    vec3 d = normalize(uSkyFwd + uSkyRight * vNdc.x + uSkyUp * vNdc.y);
    fragColor = vec4(skyColor(d), 1.0);
}
#endif
