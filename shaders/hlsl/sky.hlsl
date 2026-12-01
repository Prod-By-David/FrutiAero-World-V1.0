#include "common.hlsli"

struct VSOut {
    float4 pos : SV_Position;
    float2 ndc : TEXCOORD0;
};

// Fullscreen triangle generated from SV_VertexID (no vertex buffer, no input layout).
VSOut VSMain(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2);
    VSOut o;
    o.ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    o.pos = float4(o.ndc, 0.0, 1.0);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    float3 d = normalize(uSkyFwd.xyz + uSkyRight.xyz * i.ndc.x + uSkyUp.xyz * i.ndc.y);
    return float4(skyColor(d), 1.0);
}
