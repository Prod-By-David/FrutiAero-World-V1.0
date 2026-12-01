// Bloom pipeline in one shader: mode 0 = bright pass, 1 = separable gaussian blur, 2 = composite.
uniform sampler2D uTex0;
uniform sampler2D uTex1;
uniform int uMode;
uniform vec2 uTexel;     // 1 / size of the texture being sampled
uniform vec2 uDir;       // blur direction
uniform float uThreshold;
uniform float uBloom;

#ifdef VERTEX
out vec2 vUv;
void main() {
    vec2 uv = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUv = uv;
    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}
#endif

#ifdef FRAGMENT
in vec2 vUv;
out vec4 fragColor;
void main() {
    if (uMode == 0) {
        vec3 c = texture(uTex0, vUv).rgb;
        float lum = max(max(c.r, c.g), c.b);
        fragColor = vec4(c * smoothstep(uThreshold, uThreshold + 0.25, lum), 1.0);
    } else if (uMode == 1) {
        float w[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
        vec3 sum = texture(uTex0, vUv).rgb * w[0];
        for (int i = 1; i < 5; ++i) {
            vec2 off = uDir * uTexel * float(i) * 1.6;
            sum += (texture(uTex0, vUv + off).rgb + texture(uTex0, vUv - off).rgb) * w[i];
        }
        fragColor = vec4(sum, 1.0);
    } else {
        vec3 scene = texture(uTex0, vUv).rgb;
        vec3 glow = texture(uTex1, vUv).rgb;
        fragColor = vec4(mix(scene, glow, 0.10) + glow * uBloom, 1.0);   // soft "Aero" glow
    }
}
#endif
