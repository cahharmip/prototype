// R01/R03/R04: HDR scene + bloom -> exposure -> grade -> tone map -> sRGB-encoded 8-bit back buffer.
#include "PostCommon.hlsli"
Texture2D<float4> hdrScene : register(REG(t, SLOT_TEX_POST_IN0));
Texture2D<float4> bloomTex : register(REG(t, SLOT_TEX_POST_IN1)); // R03: half-res, already blurred wide (BloomDown/Up passes)
Texture2D<float4> dofTex : register(REG(t, SLOT_TEX_POST_IN2));   // R08: half-res background blur (rgb), unbound = no depth of field
Texture2D<float4> shaftsTex : register(REG(t, SLOT_TEX_POST_IN3));// R08: half-res light shafts, unbound = none

// ACES fitted by Stephen Hill (used in MJP's Baking Lab): sRGB -> ACES AP1-ish space, the RRT+ODT curve fit, back.
// Filmic: a toe that deepens the darks and a shoulder that rolls highlights off; bright colours drift to white.
static const float3x3 ACESInputMat =
{
    { 0.59719, 0.35458, 0.04823 },
    { 0.07600, 0.90834, 0.01566 },
    { 0.02840, 0.13383, 0.83777 }
};
static const float3x3 ACESOutputMat =
{
    { 1.60475, -0.53108, -0.07367 },
    { -0.10208, 1.10813, -0.00605 },
    { -0.00327, -0.07276, 1.07602 }
};

float3 RRTAndODTFit(float3 v)
{
    float3 a = v * (v + 0.0245786f) - 0.000090537f;
    float3 b = v * (0.983729f * v + 0.4329510f) + 0.238081f;
    return a / b;
}

float3 AcesHill(float3 c)
{
    c = mul(ACESInputMat, c);
    c = RRTAndODTFit(c);
    c = mul(ACESOutputMat, c);
    return saturate(c);
}

// Khronos PBR Neutral (2024): keeps base colours (albedo) almost 1:1 below ~0.76, compresses only the highlights.
float3 KhronosNeutral(float3 color)
{
    const float startCompression = 0.8f - 0.04f;
    const float desaturation = 0.15f;
    float x = min(color.r, min(color.g, color.b));
    float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
    color -= offset;
    float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression) return color;
    const float d = 1.0f - startCompression;
    float newPeak = 1.0f - d * d / (peak + d - startCompression);
    color *= newPeak / peak;
    float g = 1.0f - 1.0f / (desaturation * (peak - newPeak) + 1.0f);
    return lerp(color, newPeak.xxx, g);
}

// exact sRGB transfer function (IEC 61966-2-1), not the pow(1/2.2) shortcut: the darks keep their linear segment
float3 LinearToSrgb(float3 c)
{
    c = saturate(c);
    float3 lo = c * 12.92f;
    float3 hi = 1.055f * pow(c, 1.0f / 2.4f) - 0.055f;
    return lerp(hi, lo, (float3)(c <= 0.0031308f)); // per channel: 1 = take the linear segment
}

// R04 grade, in linear light before the tone map (the order film / ACES pipelines use: grade the scene, then
// the display transform). Each step is one idea a colourist would name.
float3 Grade(float3 c, float2 uv)
{
    // white balance: warm the whole frame toward the sun (+) or cool it (-)
    c *= float3(1.0f + temperature, 1.0f, 1.0f - temperature);
    // contrast around middle grey (0.18) in log space: darks go darker, lights lighter, grey stays put
    c = 0.18f * pow(max(c, 0.0f) / 0.18f, contrast);
    // split toning: tint the darks and the lights separately (cool shade, warm sun)
    float l = Luma(c);
    float t = smoothstep(0.0f, 1.0f, l / (l + 0.18f)); // 0 in deep shade .. 0.5 at mid grey .. ~1 in highlights
    c *= lerp(shadowTint.rgb, highlightTint.rgb, t);
    // saturation around the pixel's own brightness
    c = lerp(Luma(c).xxx, c, saturation);
    // vignette: corners lose a little light, like a real lens; pulls the eye to the fight in the middle
    float2 q = uv - 0.5f;
    q.x *= 16.0f / 9.0f * 0.75f; // a little wider than tall, not a circle squashed by the aspect
    c *= lerp(1.0f, smoothstep(0.95f, 0.2f, length(q)), vignette);
    return c;
}

// Render debug: exposure false colour (the camera-monitor tool cinematographers light with). Bands of stops
// relative to middle grey after exposure, over a grey copy of the image so the shapes stay readable.
float3 FalseColor(float3 exposed, float3 finalImage)
{
    float ev = log2(max(Luma(exposed), 1e-6f) / 0.18f);
    float3 base = Luma(finalImage).xxx * 0.8f;
    if (ev < -4.0f) return float3(0.1f, 0.15f, 0.9f);   // crushed: no detail left in the dark
    if (ev < -2.0f) return lerp(base, float3(0.1f, 0.7f, 0.9f), 0.6f);
    if (abs(ev) < 0.5f) return lerp(base, float3(0.2f, 0.85f, 0.25f), 0.6f); // middle grey: where a subject should sit
    if (ev > 3.0f) return float3(0.95f, 0.1f, 0.1f);    // blown: the tone map has crushed it toward white
    if (ev > 2.0f) return lerp(base, float3(0.95f, 0.85f, 0.1f), 0.6f);
    return base;
}

float4 main(FullscreenOut i) : SV_Target
{
    float3 scene = hdrScene.Load(int3(i.pos.xy, 0)).rgb;
    // R08 lens colour fringing (chromatic aberration): red and blue land slightly apart toward the screen edges,
    // like a real lens. Small on purpose: past ~0.5 % it reads as a broken screen, not a camera.
    if (chroma > 0.0f)
    {
        float2 d = (i.uv - 0.5f) * chroma * 0.01f;
        scene.r = hdrScene.SampleLevel(linearClamp, i.uv + d, 0).r;
        scene.b = hdrScene.SampleLevel(linearClamp, i.uv - d, 0).b;
    }
    // R08 depth of field: the full-res distance decides how much of the blurred copy to take (sharp edges on the
    // fighters: the half-res blur only fills in behind them)
    float blur = FarBlur(LinearDepth(LoadDepth(int2(i.pos.xy))));
    if (dofOn) scene = lerp(scene, dofTex.SampleLevel(linearClamp, i.uv, 0).rgb, blur);
    float3 shafts = shaftsTex.SampleLevel(linearClamp, i.uv, 0).rgb * shaftIntensity;
    if (debugView == 5) return float4(blur.xxx, 1.0f);
    if (debugView == 6) return float4(LinearToSrgb(AcesHill(shafts * exposure * 2.0f)), 1.0f);
    scene += shafts; // R08: light scattered by the dusty air, toward the sun
    float3 bloom = bloomTex.SampleLevel(linearClamp, i.uv, 0).rgb * bloomIntensity;
    if (debugView == 1) return float4(LinearToSrgb(scene * exposure), 1.0f); // the old 8-bit look: clip, nothing else
    if (debugView == 2) return float4(LinearToSrgb(AcesHill(bloom * exposure * 4.0f)), 1.0f); // x4: visible on its own
    float3 c = scene + bloom; // R03: light bleeds around bright things
    c *= exposure;
    float3 exposed = c;
    if (gradeOn) c = Grade(c, i.uv);
    if (op == 1) c = AcesHill(c);
    else if (op == 2) c = KhronosNeutral(c);
    if (debugView == 3) c = FalseColor(exposed, c);
    if (debugView == 4) c = Luma(c).xxx;
    float3 outColor = LinearToSrgb(c);
    // R08 film grain: a little moving noise in the final image (stronger in the mid-tones, like film), so flat
    // CG gradients read as photographed. Hash noise per pixel, new every frame.
    if (grain > 0.0f && debugView == 0)
    {
        float n = frac(sin(dot(i.pos.xy + time * 61.7f, float2(12.9898f, 78.233f))) * 43758.5453f) - 0.5f;
        float mid = 1.0f - abs(Luma(outColor) * 2.0f - 1.0f);
        outColor += n * grain * (0.4f + 0.6f * mid);
    }
    return float4(saturate(outColor), 1.0f);
}
