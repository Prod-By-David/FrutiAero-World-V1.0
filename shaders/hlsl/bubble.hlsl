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
};

VSOut VSMain(VSIn i) {
    VSOut o;
    float4 w = mul(uModel, float4(i.pos, 1.0));
    o.world = w.xyz;
    o.nrm = mul((float3x3)uModel, i.nrm);
    o.pos = mul(uViewProj, w);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    float3 N = normalize(i.nrm);
    float3 V = normalize(uCamTime.xyz - i.world);
    float ndv = max(dot(N, V), 0.0);
    float rim = pow(1.0 - ndv, 2.2);
    float3 irid = 0.5 + 0.5 * cos(6.2831853 * (ndv * 1.2 + float3(0.0, 0.33, 0.67)));   // soap-film colours
    float3 col = lerp(skyBase(reflect(-V, N)), irid, 0.45);
    col += float3(1.0, 1.0, 1.0) * pow(max(dot(N, normalize(uSun.xyz + V)), 0.0), 60.0) * 1.2;
    col = applyFog(col, i.world);
    return float4(col, clamp(0.06 + rim * 0.85, 0.0, 1.0) * uTint.a);
}
