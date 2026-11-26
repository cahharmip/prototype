//bo (with ApplySaturation) live in their own file, so the skybox can include it
#include "FrameBuffer.hlsli"

//b1
cbuffer ObjectBuffer : register(REG(b, SLOT_CB_OBJECT))
{
    matrix world;
    float fade;          // R11b: 1 = solid (must match ObjectBufferData, Types.h)
    float3 objectPadding;
};

// R11b screen-door fade (ディザ抜き / dithered transparency, as in Unreal's DitherTemporalAA and most action games):
// a body right in front of the camera drops a 4x4 Bayer share of its pixels instead of blending. Opaque, no sorting,
// the depth buffer stays right.
void DitherFade(float2 pixel)
{
    if (fade >= 1.0)
        return;
    static const float bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    uint2 p = uint2(pixel) % 4;
    clip(fade - (bayer[p.y * 4 + p.x] + 0.5) / 16.0);
}

//b.
cbuffer BoneBuffer : register(REG(b, SLOT_CB_BONES))
{
    matrix bones[MAX_SKIN_BONES]; // R09b: was 128 here vs 300 in C++; one number now (ShaderSlots.hlsli)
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

//Texture registers - used in all PS files
Texture2D tex : register(REG(t, SLOT_TEX_BASE));
SamplerState samp : register(REG(s, SLOT_SAMP_BASE));

//Return texture ambientColor, falls back to vertex color if texture slot is empty
float4 SampleBaseColor(float2 uv, float4 vertexColor)
{
    float4 texColor = tex.Sample(samp, uv);
    // one return: with /Od (Debug) an early return inside the if gives X4000 "potentially uninitialized"
    bool emptySlot = all(texColor < 0.01f);
    // R01 linear workflow: textures are sRGB views (the GPU decodes them to linear light); vertex colours are
    // authored the same way, so decode them here too (pow 2.2 is close enough for flat colours)
    float4 linearVertex = float4(pow(abs(vertexColor.rgb), 2.2f), vertexColor.a);
    return emptySlot ? linearVertex : texColor;
};
