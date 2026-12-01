// FrutiAero World HD - shared GLSL helpers. The renderer prepends "#version" + stage define + this file.
uniform mat4 uViewProj;
uniform vec4 uCamTime;    // xyz = camera position, w = time (seconds)
uniform vec4 uSun;        // xyz = direction towards the sun, w = intensity
uniform vec4 uFogParams;  // x = exponential fog density

const vec3 kHorizon = vec3(0.80, 0.96, 1.00);

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i), b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0)), d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) {
        s += a * vnoise(p);
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return s;
}

// Analytic sky gradient (also used for reflections instead of a cube map).
vec3 skyBase(vec3 d) {
    vec3 top = vec3(0.08, 0.46, 0.95);
    vec3 mid = vec3(0.35, 0.78, 1.00);
    vec3 below = vec3(0.55, 0.90, 0.92);
    vec3 c = mix(kHorizon, mid, smoothstep(0.0, 0.25, d.y));
    c = mix(c, top, smoothstep(0.2, 0.85, d.y));
    c = mix(c, below, 1.0 - smoothstep(-0.35, 0.0, d.y));
    float sd = max(dot(d, uSun.xyz), 0.0);
    c += vec3(1.0, 0.97, 0.85) * (pow(sd, 400.0) * 3.0 + pow(sd, 12.0) * 0.28) * uSun.w;
    return c;
}

// Sky with fluffy procedural clouds.
vec3 skyColor(vec3 d) {
    vec3 c = skyBase(d);
    if (d.y > 0.02) {
        vec2 uv = d.xz / (d.y + 0.28) * 1.6 + vec2(uCamTime.w * 0.012, 0.0);
        float cl = smoothstep(0.52, 0.85, fbm(uv)) * smoothstep(0.02, 0.22, d.y);
        c = mix(c, vec3(1.0), cl * 0.85);
    }
    return c;
}

vec3 applyFog(vec3 color, vec3 worldPos) {
    float dist = length(worldPos - uCamTime.xyz);
    float f = 1.0 - exp(-dist * uFogParams.x);
    return mix(color, kHorizon, clamp(f, 0.0, 0.92));
}
