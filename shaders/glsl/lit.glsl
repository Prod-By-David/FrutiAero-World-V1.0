uniform mat4 uModel;
uniform vec4 uTint;
uniform vec4 uParams;  // x = gloss, y = window pattern, z = emissive

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
out vec3 vWorld;
out vec3 vNormal;
out vec4 vColor;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vWorld = w.xyz;
    vNormal = mat3(uModel) * aNormal;
    vColor = aColor;
    gl_Position = uViewProj * w;
}
#endif

#ifdef FRAGMENT
in vec3 vWorld;
in vec3 vNormal;
in vec4 vColor;
out vec4 fragColor;
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamTime.xyz - vWorld);
    if (dot(N, V) < 0.0) N = -N;  // two-sided lighting (back-face culling is disabled)
    vec3 L = normalize(uSun.xyz);
    vec3 base = vColor.rgb * uTint.rgb;
    float gloss = uParams.x;
    vec3 emission = vec3(0.0);

    if (uParams.y > 0.0) {  // procedural skyscraper windows
        float side = 1.0 - smoothstep(0.3, 0.6, abs(N.y));
        vec2 g = vec2(vWorld.x + vWorld.z, vWorld.y) / vec2(3.0, 3.6);
        vec2 cell = floor(g), f = fract(g);
        float pane = step(0.14, f.x) * step(f.x, 0.86) * step(0.18, f.y) * step(f.y, 0.82) * side;
        float isLit = step(0.55, hash21(cell));
        vec3 glow = mix(vec3(1.0, 0.93, 0.65), vec3(0.65, 0.95, 1.0), hash21(cell + 7.7));
        base = mix(base, vec3(0.10, 0.30, 0.50), pane * (1.0 - isLit) * 0.8);
        emission = glow * pane * isLit * 0.85 * uParams.y;
    }

    float ndl = max(dot(N, L), 0.0);
    vec3 ambient = mix(vec3(0.38, 0.55, 0.50), vec3(0.62, 0.80, 0.98), N.y * 0.5 + 0.5);
    vec3 col = base * (ambient + ndl * vec3(1.0, 0.97, 0.88) * 0.85 * uSun.w);

    vec3 R = reflect(-V, N);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    col += skyBase(R) * gloss * (0.10 + 0.75 * fres);                                  // glossy sky reflection
    col += vec3(1.0) * pow(max(dot(N, normalize(L + V)), 0.0), 90.0) * gloss * 0.9;   // sun specular
    col += base * uParams.z + emission;
    col = applyFog(col, vWorld);
    fragColor = vec4(col, uTint.a);
}
#endif
