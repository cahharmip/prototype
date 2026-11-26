#include "Common.hlsli"
#include "Lighting.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    DitherFade(input.position.xy);
    PS_OUTPUT output;
    
    float4 baseColor = SampleBaseColor(input.uv, input.color);
    float4 diffuse = Lambert(input.normal, lightDirection, lightColor) * SunVisibility(input.worldPos, input.normal); // R02
    
    float4 hemisphere = lerp(groundColor, skyColor, saturate(normalize(input.normal).y * 0.5f + 0.5f));
    float4 fill = Lambert(input.normal, fillDirection, fillColor);
    float4 finalLight = ambientColor + hemisphere + diffuse + fill;
    
    output.RGBColor = float4((baseColor * finalLight).rgb, baseColor.a); // R01: alpha = the texture's (see BlinnPhong)
    output.RGBColor.rgb = ApplyFog(output.RGBColor.rgb, input.worldPos); // R04
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
};