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
    float t = uCamTime.w;
    float2 p = w.xz;
    // Three crossing sine waves; the normal is their analytic derivative.
    float h = 0.10 * sin(p.x * 0.35 + t * 1.2) + 0.07 * sin(p.y * 0.52 - t * 1.5) + 0.05 * sin((p.x + p.y) * 0.8 + t * 2.1);
    float dx = 0.10 * 0.35 * cos(p.x * 0.35 + t * 1.2) + 0.05 * 0.8 * cos((p.x + p.y) * 0.8 + t * 2.1);
    float dz = 0.07 * 0.52 * cos(p.y * 0.52 - t * 1.5) + 0.05 * 0.8 * cos((p.x + p.y) * 0.8 + t * 2.1);
    w.y += h;
    o.world = w.xyz;
    o.nrm = normalize(float3(-dx, 1.0, -dz));
    o.pos = mul(uViewProj, w);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    float3 N = normalize(i.nrm);
    float3 V = normalize(uCamTime.xyz - i.world);
    float ndv = max(dot(N, V), 0.0);
    float fres = clamp(0.15 + pow(1.0 - ndv, 3.0), 0.0, 1.0);   // Fresnel: mirror at grazing angles
    float3 body = lerp(float3(0.00, 0.50, 0.78), float3(0.25, 0.92, 0.88), ndv);
    float3 col = lerp(body, skyColor(reflect(-V, N)), fres);
    col += float3(1.0, 1.0, 1.0) * pow(max(dot(N, normalize(uSun.xyz + V)), 0.0), 220.0) * 2.0;
    col = applyFog(col, i.world);
    return float4(col, lerp(0.55, 0.96, fres));
}
