// R08 light shafts (god rays), half res (Mitchell, "Volumetric Light Scattering as a Post-Process", GPU Gems 3,
// 2007): from each pixel, step toward the sun on screen and add up what is bright AND far (sky, sunlit haze, the
// far stands), each step a little weaker. Near things (the fighters) block the rays: they cut dark streaks through.
#include "PostCommon.hlsli"
Texture2D halfTex : register(REG(t, SLOT_TEX_POST_IN0)); // rgb colour, a metres

static const int kSteps = 48;

float Source(float4 s)
{
    float far = smoothstep(shaftSourceDepth * 0.5f, shaftSourceDepth, s.a);
    return far * max(Luma(s.rgb) - shaftThreshold, 0.0f);
}

float4 main(FullscreenOut i) : SV_Target
{
    if (sunVisible <= 0.0f) return 0;
    float2 delta = (i.uv - sunUv) * shaftDensity / kSteps;
    float2 uv = i.uv;
    float illumination = 1.0f;
    float sum = 0.0f;
    [loop] for (int k = 0; k < kSteps; ++k)
    {
        uv -= delta;
        sum += Source(halfTex.SampleLevel(linearClamp, uv, 0)) * illumination;
        illumination *= shaftDecay;
    }
    return float4(shaftColor.rgb * (sum / kSteps) * sunVisible, 1.0f);
}
