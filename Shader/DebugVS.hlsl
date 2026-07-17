#include "Common.hlsli"

struct DebugVSIn
{
    float3 pos : POSITION;
    float4 color : COLOR;
};

struct DebugVSOut
{
    float4 pos : SV_POSITION;
    float4 color : COLOR;
};

DebugVSOut main(DebugVSIn input)
{
    DebugVSOut output;
    output.pos = mul(mul(float4(input.pos, 1.0f), view), projection);
    output.color = input.color;
	return output;
}