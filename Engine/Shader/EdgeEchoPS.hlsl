// Screen-edge echo, step 1 (half res): the history. Each frame keeps most of last frame's echo, read a little
// closer to the centre, so what was there drifts OUTWARD like wind; the current frame is mixed in underneath.
// A still world leaves radial streaks, a moving one leaves afterimages. Step 2 (EdgeEchoMixPS) shows it at the
// edges only. The numbers are already per frame (PostProcess turns the per-1/60 s data into this frame's step).
#include "PostCommon.hlsli"
Texture2D<float4> scene : register(REG(t, SLOT_TEX_POST_IN0));   // this frame's HDR scene
Texture2D<float4> history : register(REG(t, SLOT_TEX_POST_IN1)); // last frame's echo (this pass's own output)

float4 main(FullscreenOut i) : SV_Target
{
    float3 now = scene.SampleLevel(linearClamp, i.uv, 0).rgb; // one bilinear tap = the 2x2 average
    now = min(max(now, 0.0f), 64.0f);
    if (echoFirst != 0) return float4(now, 1.0f); // just started: no stale frames from an earlier echo
    float2 q = i.uv - 0.5f;
    // the wind: read where the echo was a moment ago, a little further in
    float2 from = 0.5f + q * (1.0f - echoPush);
    // gusts: a slow wave across the flow, so the streaks waver like moving air instead of a clean zoom blur
    float len = max(length(q), 1e-4f);
    float angle = atan2(q.y, q.x);
    float gust = sin(angle * gustWaves + time * gustSpeed) * (1.0f - gustDetail) +
                 sin(angle * gustDetailWaves - time * gustDetailSpeed) * gustDetail;
    from += float2(-q.y, q.x) / len * gust * echoWobble;
    float3 past = history.SampleLevel(linearClamp, from, 0).rgb;
    past = min(max(past, 0.0f), 64.0f);
    return float4(lerp(now, past, echoPersistence), 1.0f);
}
