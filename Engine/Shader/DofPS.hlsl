// R08 depth of field, far background only (half res). A disc of samples on a golden-angle spiral (Vogel disc:
// even coverage, no grid pattern). Each sample counts only if ITS OWN blur reaches this pixel (scatter-as-gather,
// Jimenez, CoD: Advanced Warfare, SIGGRAPH 2014): a sharp fighter in front never smears onto the blurred arena.
// Output: rgb blurred, a = this pixel's blur amount.
#include "PostCommon.hlsli"
Texture2D halfTex : register(REG(t, SLOT_TEX_POST_IN0)); // rgb colour, a metres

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
        float w = saturate(sRadius - r + 1.0f); // the sample's own blur must reach this far
        sum += s.rgb * w;
        weight += w;
    }
    return float4(sum / weight, blur);
}
