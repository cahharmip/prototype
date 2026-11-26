#include "FrameBuffer.hlsli"

struct ParticleVSIn
{
    float3 pos : POSITION;     // already in world space (the CPU builds the quad)
    float2 uvA : TEXCOORD0;    // streak: (across, along); textured: this flipbook frame
    float2 uvB : TEXCOORD1;    // textured: the next frame
    float4 color : COLOR;      // linear HDR colour, alpha
    float4 params : TEXCOORD2; // x frame blend, y additive, z 1/soft distance, w kind (0 streak / 1 textured, +2 keep colour)
};

struct ParticleVSOut
{
    float4 pos : SV_POSITION;
    float2 uvA : TEXCOORD0;
    float2 uvB : TEXCOORD1;
    float4 color : COLOR;
    float4 params : TEXCOORD2;
    float viewDepth : TEXCOORD3; // distance along the view (clip w): the soft fade compares it with the scene's
};

ParticleVSOut main(ParticleVSIn input)
{
    ParticleVSOut output;
    output.pos = mul(mul(float4(input.pos, 1.0f), view), projection); // same convention as DebugVS
    output.uvA = input.uvA;
    output.uvB = input.uvB;
    output.color = input.color;
    output.params = input.params;
    output.viewDepth = output.pos.w;
    return output;
}
