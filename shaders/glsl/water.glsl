uniform mat4 uModel;

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
out vec3 vWorld;
out vec3 vNormal;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    float t = uCamTime.w;
    vec2 p = w.xz;
    // Three crossing sine waves; the normal is their analytic derivative.
    float h = 0.10 * sin(p.x * 0.35 + t * 1.2) + 0.07 * sin(p.y * 0.52 - t * 1.5) + 0.05 * sin((p.x + p.y) * 0.8 + t * 2.1);
    float dx = 0.10 * 0.35 * cos(p.x * 0.35 + t * 1.2) + 0.05 * 0.8 * cos((p.x + p.y) * 0.8 + t * 2.1);
    float dz = 0.07 * 0.52 * cos(p.y * 0.52 - t * 1.5) + 0.05 * 0.8 * cos((p.x + p.y) * 0.8 + t * 2.1);
    w.y += h;
    vWorld = w.xyz;
    vNormal = normalize(vec3(-dx, 1.0, -dz));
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
    float fres = clamp(0.15 + pow(1.0 - ndv, 3.0), 0.0, 1.0);   // Fresnel: mirror at grazing angles
    vec3 body = mix(vec3(0.00, 0.50, 0.78), vec3(0.25, 0.92, 0.88), ndv);
    vec3 col = mix(body, skyColor(reflect(-V, N)), fres);
    col += vec3(1.0) * pow(max(dot(N, normalize(uSun.xyz + V)), 0.0), 220.0) * 2.0;
    col = applyFog(col, vWorld);
    fragColor = vec4(col, mix(0.55, 0.96, fres));
}
#endif
