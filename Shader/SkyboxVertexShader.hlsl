#include "Common.hlsli"

struct SKYBOX_VS_OUTPUT
{
    float4 position : SV_POSITION;
    float3 direction : TEXCOORD0;
};

SKYBOX_VS_OUTPUT main(VS_INPUT input)
{
    SKYBOX_VS_OUTPUT output;
    output.direction = input.position; // local position on the cube = direction from its center
    float4 worldPosition = mul(float4(input.position, 1.0f), world);
    output.position = mul(mul(worldPosition, view), projection);
    return output;
};
