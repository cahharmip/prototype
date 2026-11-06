cbuffer ModelViewProjectionConstantBuffer : register(b0)
{
	matrix world;     // world matrix for object
	matrix view;       // view matrix
	matrix projection; // projection matrix
    float3 lightDirection;
    float padding;
    float4 lightColor;
    float4 ambientColor;
};

struct VS_INPUT
{
    float3 position : POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
    float3 normal : NORMAL;
};

struct VS_OUTPUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
    float3 normal : NORMAL;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    float4 pos = float4(input.position, 1.0f);
    //transform world to camera
    pos = mul(pos, world);
    pos = mul(pos, view);
    pos = mul(pos, projection);
    output.position = pos;
    output.uv = input.uv;
    output.color = input.color;
    output.normal = mul(input.normal, (float3x3) world);//transform normal to world space
    return output;
}
