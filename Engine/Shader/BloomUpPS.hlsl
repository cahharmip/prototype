// R03 bloom, up: a 3x3 tent blur of the smaller mip, ADDED onto the bigger one (blend state ONE + ONE).
// Each mip adds a wider blur, so the final glow has a bright tight core and a long soft tail, like lens glare.
#include "PostCommon.hlsli"
Texture2D src : register(REG(t, SLOT_TEX_POST_IN0));

float3 S(float2 uv) { return src.SampleLevel(linearClamp, uv, 0).rgb; }

float4 main(FullscreenOut i) : SV_Target
{
    float2 d = srcTexel * bloomRadius;
    float2 uv = i.uv;
    float3 s = S(uv) * 4.0f;
    s += (S(uv + float2(-d.x, 0)) + S(uv + float2(d.x, 0)) + S(uv + float2(0, -d.y)) + S(uv + float2(0, d.y))) * 2.0f;
    s += S(uv + float2(-d.x, -d.y)) + S(uv + float2(d.x, -d.y)) + S(uv + float2(-d.x, d.y)) + S(uv + float2(d.x, d.y));
    return float4(s / 16.0f, 1.0f);
}
