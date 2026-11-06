#include "FrameBuffer.hlsli"

struct ParticleVSIn
{
    float3 pos : POSITION; // already in world space (the CPU builds the camera-facing streak)
    float2 uv : TEXCOORD;
    float4 color : COLOR;
};

struct ParticleVSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
};

ParticleVSOut main(ParticleVSIn input)
{
    ParticleVSOut output;
    output.pos = mul(mul(float4(input.pos, 1.0f), view), projection); // same convention as DebugVS
    output.uv = input.uv;
    output.color = input.color;
    return output;
}
