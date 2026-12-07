Texture2D tex : register(t0);
SamplerState samp : register(s0);

cbuffer ModelViewProjectionConstantBuffer : register(b0)
{
    matrix world;
    matrix view;
    matrix projection;
    float3 lightDirection;
    float padding;
    float4 lightColor;
    float4 ambientColor;
};

struct PS_INPUT
{
	float4 position : SV_POSITION;
	float2 uv    : TEXCOORD;
	float4 color : COLOR;
    float3 normal : NORMAL;
};

struct PS_OUTPUT
{
	float4 RGBColor : SV_TARGET;
};

PS_OUTPUT main(PS_INPUT In)
{
    PS_OUTPUT output;
    float4 texColor = tex.Sample(samp, In.uv);
    float4 baseColor;
    if (texColor.a < 0.01f && texColor.r < 0.01f && texColor.g < 0.01f && texColor.b < 0.01f)
        baseColor = In.color;
    else
        baseColor = texColor;
    
    float3 n = normalize(In.normal);
    float3 l = normalize(-lightDirection);
    float diff = max(dot(n, l), 0.0f);
    
    float4 diffuse = diff * lightColor;
    float4 finalLight = ambientColor + diffuse;
    
    output.RGBColor = baseColor * finalLight;
    return output;
}