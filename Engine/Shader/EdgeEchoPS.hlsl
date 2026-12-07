#include "PostCommon.hlsli"
Texture2D<float4> scene : register(REG(t, SLOT_TEX_POST_IN0));
Texture2D<float4> history : register(REG(t, SLOT_TEX_POST_IN1));

float4 main(FullscreenOut i) : SV_Target
{
    float3 now = scene.SampleLevel(linearClamp, i.uv, 0).rgb;
    now = min(max(now, 0.0f), 64.0f);
    if (echoFirst != 0) return float4(now, 1.0f);
    float2 q = i.uv - 0.5f;
    float2 from = 0.5f + q * (1.0f - echoPush);
    float len = max(length(q), 1e-4f);
    float angle = atan2(q.y, q.x);
    float gust = sin(angle * gustWaves + time * gustSpeed) * (1.0f - gustDetail) +
                 sin(angle * gustDetailWaves - time * gustDetailSpeed) * gustDetail;
    from += float2(-q.y, q.x) / len * gust * echoWobble;
    float3 past = history.SampleLevel(linearClamp, from, 0).rgb;
    past = min(max(past, 0.0f), 64.0f);
    return float4(lerp(now, past, echoPersistence), 1.0f);
}
