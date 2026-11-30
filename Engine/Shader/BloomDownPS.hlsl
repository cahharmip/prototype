// R03 bloom, down: 13 taps in 5 overlapping 4x4 boxes (Jimenez, "Next Generation Post Processing in Call of Duty:
// Advanced Warfare", SIGGRAPH 2014). Wider and smoother than a 2x2 average, so the glow doesn't flicker or go blocky.
#include "PostCommon.hlsli"
Texture2D src : register(REG(t, SLOT_TEX_POST_IN0));

float3 S(float2 uv) { return src.SampleLevel(linearClamp, uv, 0).rgb; }

// first pass only: each box is weighted by 1/(1+brightness) (Karis average), so one blazing pixel (a spark's
// core) can't turn into a big blinking blob
float KarisWeight(float3 box) { return 1.0f / (1.0f + Luma(box)); }

// soft-knee threshold: only light brighter than the threshold blooms, with a smooth start instead of a hard cut
float3 Prefilter(float3 c)
{
    float br = max(c.r, max(c.g, c.b));
    c = min(max(c, 0.0f), 64.0f);
    float knee = bloomThreshold * 0.5f + 1e-4f;
    float soft = clamp(br - bloomThreshold + knee, 0.0f, 2.0f * knee);
    soft = soft * soft / (4.0f * knee);
    return c * (max(soft, br - bloomThreshold) / max(br, 1e-4f));
}

float4 main(FullscreenOut i) : SV_Target
{
    float2 t = srcTexel;
    float2 uv = i.uv;
    float3 a = S(uv + t * float2(-2, 2)), b = S(uv + t * float2(0, 2)), c = S(uv + t * float2(2, 2));
    float3 d = S(uv + t * float2(-2, 0)), e = S(uv), f = S(uv + t * float2(2, 0));
    float3 g = S(uv + t * float2(-2, -2)), h = S(uv + t * float2(0, -2)), k = S(uv + t * float2(2, -2));
    float3 j = S(uv + t * float2(-1, 1)), l = S(uv + t * float2(1, 1));
    float3 m = S(uv + t * float2(-1, -1)), n = S(uv + t * float2(1, -1));

    float3 o;
    if (firstPass)
    {
        float3 b0 = (j + l + m + n) * 0.25f, b1 = (a + b + d + e) * 0.25f, b2 = (b + c + e + f) * 0.25f;
        float3 b3 = (d + e + g + h) * 0.25f, b4 = (e + f + h + k) * 0.25f;
        // the centre box counts for half, the 4 corner boxes an eighth each, then the Karis weights on top
        float w0 = 0.5f * KarisWeight(b0), w1 = 0.125f * KarisWeight(b1), w2 = 0.125f * KarisWeight(b2);
        float w3 = 0.125f * KarisWeight(b3), w4 = 0.125f * KarisWeight(b4);
        float3 avg = (b0 * w0 + b1 * w1 + b2 * w2 + b3 * w3 + b4 * w4) / (w0 + w1 + w2 + w3 + w4);
        o = Prefilter(avg); // keep only what's above the threshold
    }
    else
    {
        o = e * 0.125f + (a + c + g + k) * 0.03125f + (b + d + f + h) * 0.0625f + (j + l + m + n) * 0.125f;
    }
    return float4(max(o, 0.0f), 1.0f);
}
