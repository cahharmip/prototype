#include "PostCommon.hlsli"
Texture2D<float4> scene : register(REG(t, SLOT_TEX_POST_IN0));
Texture2D<float4> history : register(REG(t, SLOT_TEX_POST_IN1));

float Hash1(float x) { return frac(sin(x * 127.1f) * 43758.5453f); }
float Noise1(float x, float period)
{
    float i = floor(x), f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    float a = i - period * floor(i / period), b = a + 1.0f == period ? 0.0f : a + 1.0f;
    return lerp(Hash1(a), Hash1(b), f);
}

float4 main(FullscreenOut i) : SV_Target
{
    float3 now = scene.Load(int3(i.pos.xy, 0)).rgb;
    float2 q = (i.uv - 0.5f) * 2.0f;
    float r = length(q);
    float k = smoothstep(echoInner, echoOuter, r) * echoStrength * echoMix;
    float around = (atan2(q.y, q.x) / 6.2831853f + 0.5f) * rayCount;
    float fineCells = rayCount * rayDetailScale;
    float rays = Noise1(around + time * rayDrift, rayCount) * (1.0f - rayDetail) +
                 Noise1(around * rayDetailScale - time * rayDrift * rayDetailSpeed, fineCells) * rayDetail;
    k *= lerp(1.0f, saturate(rays * rayContrast - rayCut), echoStreaks);
    float3 echo = history.SampleLevel(linearClamp, i.uv, 0).rgb * echoTint;
    return float4(lerp(now, echo, k), 1.0f);
}
