#include "Common.hlsli"
#include "Lighting.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;
    
    float4 baseColor = SampleBaseColor(input.uv, input.color);
    float sun = SunVisibility(input.worldPos, input.normal); // R02: only the sun is blocked; sky + fill still reach
    float4 diffuse = Lambert(input.normal, lightDirection, lightColor) * sun;
    float4 specular = BlinnPhong(input.normal, lightDirection, input.worldPos, cameraPos, lightColor, shininess, specularIntensity) * sun;
    
    // hemisphere ambient: sky colour from above, ground colour from below, blended by where the normal points
    float4 hemisphere = lerp(groundColor, skyColor, saturate(normalize(input.normal).y * 0.5f + 0.5f));
    float4 fill = Lambert(input.normal, fillDirection, fillColor);
    // R01: no saturate. The HDR target keeps light above 1.0 and the tone map rolls it off later.
    // Alpha stays the texture's: the light colours' alpha (1 each) used to add up past 1 and was only clamped away.
    output.RGBColor = float4((baseColor * (ambientColor + hemisphere + diffuse + fill) + specular).rgb, baseColor.a);
    output.RGBColor.rgb = ApplyFog(output.RGBColor.rgb, input.worldPos); // R04
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
};