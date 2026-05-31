#include "Common.hlsli"

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    float4 pos = float4(input.position, 1.0f);
    float4 worldPosition = mul(pos, world);
    output.worldPos = worldPosition.xyz;
    output.position = mul(mul(worldPosition, view), projection);
    output.uv = input.uv;
    output.color = input.color;
    output.normal = mul(input.normal, (float3x3) world);
    return output;
};