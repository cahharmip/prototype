#include "Common.hlsli"
#include "Lighting.hlsli"

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;
    
    float4 baseColor = SampleBaseColor(input.uv, input.color);
    float4 diffuse = Lambert(input.normal, lightDirection, lightColor);
    float4 specular = BlinnPhong(input.normal, lightDirection, input.worldPos, cameraPos, lightColor, shininess, specularIntensity);
    
    output.RGBColor = saturate(baseColor * (ambientColor + diffuse) + specular);
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
};