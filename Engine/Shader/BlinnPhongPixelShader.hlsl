#include "Common.hlsli"
#include "Lighting.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;
    
    float4 baseColor = SampleBaseColor(input.uv, input.color);
    float4 diffuse = Lambert(input.normal, lightDirection, lightColor);
    float4 specular = BlinnPhong(input.normal, lightDirection, input.worldPos, cameraPos, lightColor, shininess, specularIntensity);
    
    // hemisphere ambient: sky colour from above, ground colour from below, blended by where the normal points
    float4 hemisphere = lerp(groundColor, skyColor, saturate(normalize(input.normal).y * 0.5f + 0.5f));
    float4 fill = Lambert(input.normal, fillDirection, fillColor);
    output.RGBColor = saturate(baseColor * (ambientColor + hemisphere + diffuse + fill) + specular);
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
};