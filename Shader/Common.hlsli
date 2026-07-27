//bo
cbuffer FrameBuffer : register(b0)
{
    matrix view;
    matrix projection;
    float3 lightDirection;
    float padding;
    float4 lightColor;
    float4 ambientColor;
    float3 cameraPos;
    float padding2;
};

//b1
cbuffer ObjectBuffer : register(b1)
{
    matrix world;
};

//b.
cbuffer BoneBuffer : register(b3)
{
    matrix bones[128];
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
Texture2D tex : register(t0);
SamplerState samp : register(s0);

//Return texture ambientColor, falls back to vertex color if texture slot is empty
float4 SampleBaseColor(float2 uv, float4 vertexColor)
{
    float4 texColor = tex.Sample(samp, uv);
    if (texColor.a < 0.01f && texColor.r < 0.01f && texColor.g < 0.01f && texColor.b < 0.01f)
    {
        return vertexColor;
    }
    return texColor;
};
