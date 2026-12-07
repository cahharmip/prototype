#include "FrameBuffer.hlsli"

cbuffer ObjectBuffer : register(REG(b, SLOT_CB_OBJECT))
{
    matrix world;
    float fade;
    float3 objectPadding;
};

void DitherFade(float2 pixel)
{
    if (fade >= 1.0)
        return;
    static const float bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    uint2 p = uint2(pixel) % 4;
    clip(fade - (bayer[p.y * 4 + p.x] + 0.5) / 16.0);
}

cbuffer BoneBuffer : register(REG(b, SLOT_CB_BONES))
{
    matrix bones[MAX_SKIN_BONES];
}

struct VS_INPUT
{
    float3 position : POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
    float3 normal : NORMAL;
    int4   bIdx : BONEINDICES;
    float4 bWeight : BONEWEIGHTS;
};

struct VS_OUTPUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float3 worldPos : TEXCOORD1;
};

struct PS_INPUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float3 worldPos : TEXCOORD1;
};

struct PS_OUTPUT
{
    float4 RGBColor : SV_Target;
};

Texture2D tex : register(REG(t, SLOT_TEX_BASE));
SamplerState samp : register(REG(s, SLOT_SAMP_BASE));

float4 SampleBaseColor(float2 uv, float4 vertexColor)
{
    float4 texColor = tex.Sample(samp, uv);
    bool emptySlot = all(texColor < 0.01f);
    float4 linearVertex = float4(pow(abs(vertexColor.rgb), 2.2f), vertexColor.a);
    return emptySlot ? linearVertex : texColor;
};
