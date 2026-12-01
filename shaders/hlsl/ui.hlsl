#include "common.hlsli"

struct VSIn {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float4 col : COLOR;
};

struct VSOut {
    float4 pos : SV_Position;
    float4 col : TEXCOORD0;
};

VSOut VSMain(VSIn i) {
    VSOut o;
    o.pos = float4(i.pos.xy, 0.0, 1.0);   // already in normalised device coordinates
    o.col = i.col;
    return o;
}

float4 PSMain(VSOut i) : SV_Target { return i.col; }
