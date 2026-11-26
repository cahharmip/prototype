#include "Common.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    DitherFade(input.position.xy);
    PS_OUTPUT output;
    output.RGBColor = SampleBaseColor(input.uv, input.color);
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
}