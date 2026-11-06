#include "Common.hlsli"

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;

    float4x4 skin =
        bones[input.bIdx.x] * input.bWeight.x +
        bones[input.bIdx.y] * input.bWeight.y +
        bones[input.bIdx.z] * input.bWeight.z +
        bones[input.bIdx.w] * input.bWeight.w;

    float4 pos = mul(float4(input.position, 1.0f), skin); // skin first
    float4 worldPosition = mul(pos, world);
    output.worldPos = worldPosition.xyz;
    output.position = mul(mul(worldPosition, view), projection);
    output.uv = input.uv;
    output.color = input.color;
    float3 skinnedNormal = mul(input.normal, (float3x3) skin);
    output.normal = mul(skinnedNormal, (float3x3) world);
    return output;
}