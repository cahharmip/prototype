#include "Common.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;

    float2 centered = input.uv - 0.5f;
    float dist = length(centered) * 2.0f; // 0 at center, 1 at quad edge

    float alpha = 1.0f - smoothstep(0.4f, 1.0f, dist); // soft blurred falloff
    alpha *= 0.5f; // max opacity, keeps it a soft shadow rather than solid black

    output.RGBColor = float4(0.0f, 0.0f, 0.0f, alpha);
    return output;
};
