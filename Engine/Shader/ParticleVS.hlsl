#include "FrameBuffer.hlsli"

struct ParticleVSIn
{
    float3 pos : POSITION;
    float2 uvA : TEXCOORD0;
    float2 uvB : TEXCOORD1;
    float4 color : COLOR;
    float4 params : TEXCOORD2;
};

struct ParticleVSOut
{
    float4 pos : SV_POSITION;
    float2 uvA : TEXCOORD0;
    float2 uvB : TEXCOORD1;
    float4 color : COLOR;
    float4 params : TEXCOORD2;
    float viewDepth : TEXCOORD3;
};

ParticleVSOut main(ParticleVSIn input)
{
    ParticleVSOut output;
    output.pos = mul(mul(float4(input.pos, 1.0f), view), projection);
    output.uvA = input.uvA;
    output.uvB = input.uvB;
    output.color = input.color;
    output.params = input.params;
    output.viewDepth = output.pos.w;
    return output;
}
