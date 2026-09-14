TextureCube skyTex : register(t0);
SamplerState skySamp : register(s0);

struct SKYBOX_PS_INPUT
{
    float4 position : SV_POSITION;
    float3 direction : TEXCOORD0;
};

float4 main(SKYBOX_PS_INPUT input) : SV_Target
{
    return skyTex.Sample(skySamp, normalize(input.direction));
};
