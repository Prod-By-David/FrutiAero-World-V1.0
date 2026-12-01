#include "common.hlsli"

struct VSIn {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float4 col : COLOR;
};

struct VSOut {
    float4 pos : SV_Position;
    float3 world : TEXCOORD0;
    float3 nrm : TEXCOORD1;
    float4 col : TEXCOORD2;
};

VSOut VSMain(VSIn i) {
    VSOut o;
    float4 w = mul(uModel, float4(i.pos, 1.0));
    o.world = w.xyz;
    o.nrm = mul((float3x3)uModel, i.nrm);
    o.col = i.col;
    o.pos = mul(uViewProj, w);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    float3 N = normalize(i.nrm);
    float3 V = normalize(uCamTime.xyz - i.world);
    if (dot(N, V) < 0.0) N = -N;  // two-sided lighting (back-face culling is disabled)
    float3 L = normalize(uSun.xyz);
    float3 base = i.col.rgb * uTint.rgb;
    float gloss = uParams.x;
    float3 emission = float3(0.0, 0.0, 0.0);

    if (uParams.y > 0.0) {  // procedural skyscraper windows
        float side = 1.0 - smoothstep(0.3, 0.6, abs(N.y));
        float2 g = float2(i.world.x + i.world.z, i.world.y) / float2(3.0, 3.6);
        float2 cell = floor(g), f = frac(g);
        float pane = step(0.14, f.x) * step(f.x, 0.86) * step(0.18, f.y) * step(f.y, 0.82) * side;
        float isLit = step(0.55, hash21(cell));
        float3 glow = lerp(float3(1.0, 0.93, 0.65), float3(0.65, 0.95, 1.0), hash21(cell + 7.7));
        base = lerp(base, float3(0.10, 0.30, 0.50), pane * (1.0 - isLit) * 0.8);
        emission = glow * pane * isLit * 0.85 * uParams.y;
    }

    float ndl = max(dot(N, L), 0.0);
    float3 ambient = lerp(float3(0.38, 0.55, 0.50), float3(0.62, 0.80, 0.98), N.y * 0.5 + 0.5);
    float3 col = base * (ambient + ndl * float3(1.0, 0.97, 0.88) * 0.85 * uSun.w);

    float3 R = reflect(-V, N);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    col += skyBase(R) * gloss * (0.10 + 0.75 * fres);                                          // glossy sky reflection
    col += float3(1.0, 1.0, 1.0) * pow(max(dot(N, normalize(L + V)), 0.0), 90.0) * gloss * 0.9; // sun specular
    col += base * uParams.z + emission;
    col = applyFog(col, i.world);
    return float4(col, uTint.a);
}
