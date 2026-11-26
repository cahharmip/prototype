// R01: HDR scene -> exposure -> tone map -> sRGB-encoded 8-bit back buffer.
Texture2D<float4> hdrScene : register(t0);

cbuffer PostBuffer : register(b0)
{
    float exposure; // 2^EV
    int op;         // 0 clamp, 1 ACES (Hill fit), 2 Khronos PBR Neutral
    float2 pad;
};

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

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD) : SV_Target
{
    float3 c = hdrScene.Load(int3(pos.xy, 0)).rgb * exposure;
    if (op == 1) c = AcesHill(c);
    else if (op == 2) c = KhronosNeutral(c);
    return float4(LinearToSrgb(c), 1.0f);
}
