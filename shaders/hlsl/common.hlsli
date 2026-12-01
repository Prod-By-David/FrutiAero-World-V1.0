// FrutiAero World HD - shared HLSL helpers (Direct3D 11, shader model 5.0).
// Matrices are uploaded column-major, exactly like the OpenGL backend, so mul(M, v) is used everywhere.

cbuffer FrameCB : register(b0) {
    float4x4 uViewProj;
    float4 uCamTime;     // xyz = camera position, w = time (seconds)
    float4 uSun;         // xyz = direction towards the sun, w = intensity
    float4 uFogParams;   // x = exponential fog density
    float4 uSkyRight;    // camera basis; right/up are pre-scaled by tan(fov/2)
    float4 uSkyUp;
    float4 uSkyFwd;
};

cbuffer DrawCB : register(b1) {
    float4x4 uModel;
    float4 uTint;
    float4 uParams;      // x = gloss, y = window pattern, z = emissive
};

cbuffer PostCB : register(b2) {
    float4 uPost;        // x = mode (0 bright pass, 1 blur, 2 composite), y = threshold, z = bloom strength
    float4 uTexelDir;    // xy = texel size, zw = blur direction
};

static const float3 kHorizon = float3(0.80, 0.96, 1.00);

float hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float vnoise(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i), b = hash21(i + float2(1.0, 0.0));
    float c = hash21(i + float2(0.0, 1.0)), d = hash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float fbm(float2 p) {
    float s = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 4; ++i) {
        s += a * vnoise(p);
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return s;
}

// Analytic sky gradient (also used for reflections instead of a cube map).
float3 skyBase(float3 d) {
    float3 top = float3(0.08, 0.46, 0.95);
    float3 mid = float3(0.35, 0.78, 1.00);
    float3 below = float3(0.55, 0.90, 0.92);
    float3 c = lerp(kHorizon, mid, smoothstep(0.0, 0.25, d.y));
    c = lerp(c, top, smoothstep(0.2, 0.85, d.y));
    c = lerp(c, below, 1.0 - smoothstep(-0.35, 0.0, d.y));
    float sd = max(dot(d, uSun.xyz), 0.0);
    c += float3(1.0, 0.97, 0.85) * (pow(sd, 400.0) * 3.0 + pow(sd, 12.0) * 0.28) * uSun.w;
    return c;
}

// Sky with fluffy procedural clouds.
float3 skyColor(float3 d) {
    float3 c = skyBase(d);
    if (d.y > 0.02) {
        float2 uv = d.xz / (d.y + 0.28) * 1.6 + float2(uCamTime.w * 0.012, 0.0);
        float cl = smoothstep(0.52, 0.85, fbm(uv)) * smoothstep(0.02, 0.22, d.y);
        c = lerp(c, float3(1.0, 1.0, 1.0), cl * 0.85);
    }
    return c;
}

float3 applyFog(float3 color, float3 worldPos) {
    float dist = length(worldPos - uCamTime.xyz);
    float f = 1.0 - exp(-dist * uFogParams.x);
    return lerp(color, kHorizon, clamp(f, 0.0, 0.92));
}
