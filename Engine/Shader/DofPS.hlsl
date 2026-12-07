#include "PostCommon.hlsli"
Texture2D halfTex : register(REG(t, SLOT_TEX_POST_IN0));

static const int kTaps = 32;
static const float kGoldenAngle = 2.39996323f;

float4 main(FullscreenOut i) : SV_Target
{
    float4 center = halfTex.SampleLevel(linearClamp, i.uv, 0);
    float blur = FarBlur(center.a);
    float radius = blur * maxBlurPx;
    if (radius < 0.5f) return float4(center.rgb, blur);

    float3 sum = center.rgb;
    float weight = 1.0f;
    [unroll] for (int k = 0; k < kTaps; ++k)
    {
        float r = sqrt(((float)k + 0.5f) / kTaps) * radius;
        float a = (float)k * kGoldenAngle;
        float4 s = halfTex.SampleLevel(linearClamp, i.uv + float2(cos(a), sin(a)) * r * halfTexel, 0);
        float sRadius = FarBlur(s.a) * maxBlurPx;
        float w = saturate(sRadius - r + 1.0f);
        sum += s.rgb * w;
        weight += w;
    }
    return float4(sum / weight, blur);
}
