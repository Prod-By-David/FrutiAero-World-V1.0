uniform mat4 uModel;
uniform vec4 uTint;

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
out vec3 vWorld;
out vec3 vNormal;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vWorld = w.xyz;
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uViewProj * w;
}
#endif

#ifdef FRAGMENT
in vec3 vWorld;
in vec3 vNormal;
out vec4 fragColor;
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamTime.xyz - vWorld);
    float ndv = max(dot(N, V), 0.0);
    float rim = pow(1.0 - ndv, 2.2);
    vec3 irid = 0.5 + 0.5 * cos(6.2831853 * (ndv * 1.2 + vec3(0.0, 0.33, 0.67)));   // soap-film colours
    vec3 col = mix(skyBase(reflect(-V, N)), irid, 0.45);
    col += vec3(1.0) * pow(max(dot(N, normalize(uSun.xyz + V)), 0.0), 60.0) * 1.2;
    col = applyFog(col, vWorld);
    fragColor = vec4(col, clamp(0.06 + rim * 0.85, 0.0, 1.0) * uTint.a);
}
#endif
