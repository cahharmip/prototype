// b0 of the post passes: must match PostProcess::Constants
cbuffer PostBuffer : register(b0)
{
    float exposure;      // 2^EV
    int op;              // tone map: 0 clamp, 1 ACES (Hill fit), 2 Khronos PBR Neutral
    float bloomIntensity;
    float bloomThreshold;
    float2 srcTexel;     // 1 / size of the texture being read
    float bloomRadius;
    int firstPass;
    float temperature;
    float contrast;
    float saturation;
    float vignette;
    float4 shadowTint;
    float4 highlightTint;
    int gradeOn;
    int debugView;      // 0 final, 1 no post, 2 bloom only, 3 exposure false colour, 4 luminance
    float2 postPad;
};

SamplerState linearClamp : register(s0);

float Luma(float3 c) { return dot(c, float3(0.2126f, 0.7152f, 0.0722f)); } // Rec. 709, linear light

struct FullscreenOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
};
