// Bloom pipeline in one shader: mode 0 = bright pass, 1 = separable gaussian blur, 2 = composite.
#include "common.hlsli"

Texture2D uTex0 : register(t0);
Texture2D uTex1 : register(t1);
SamplerState uSamp : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOut VSMain(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2);
    VSOut o;
    o.uv = uv;
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    int mode = (int)(uPost.x + 0.5);
    if (mode == 0) {
        float3 c = uTex0.SampleLevel(uSamp, i.uv, 0).rgb;
        float lum = max(max(c.r, c.g), c.b);
        return float4(c * smoothstep(uPost.y, uPost.y + 0.25, lum), 1.0);
    } else if (mode == 1) {
        static const float w[5] = {0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216};
        float3 sum = uTex0.SampleLevel(uSamp, i.uv, 0).rgb * w[0];
        [unroll] for (int k = 1; k < 5; ++k) {
            float2 off = uTexelDir.zw * uTexelDir.xy * (float)k * 1.6;
            sum += (uTex0.SampleLevel(uSamp, i.uv + off, 0).rgb + uTex0.SampleLevel(uSamp, i.uv - off, 0).rgb) * w[k];
        }
        return float4(sum, 1.0);
    }
    float3 scene = uTex0.SampleLevel(uSamp, i.uv, 0).rgb;
    float3 glow = uTex1.SampleLevel(uSamp, i.uv, 0).rgb;
    return float4(lerp(scene, glow, 0.10) + glow * uPost.z, 1.0);   // soft "Aero" glow
}
