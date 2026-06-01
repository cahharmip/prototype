//include this in any PS that needs lighting

cbuffer MaterialBuffer : register(b2)
{
    float shininess;
    float specularIntensity;
    float3 matPadding;
};

//Lambert diffuse
float4 Lambert(float3 normal, float3 lightDir, float4 lightColor)
{
    float3 n = normalize(normal);
    float3 l = normalize(-lightDir);
    float diff = max(dot(n, l), 0.0f);
    return diff * lightColor;
};

//Blinn-Phong specular
float4 BlinnPhong(float3 normal, float3 lightDir, float3 worldPos, float3 camPos, float4 lightColor, float shininess, float specularIntensity)
{
    float3 n = normalize(normal);
    float3 l = normalize(-lightDir);
    float3 v = normalize(camPos - worldPos);
    float3 h = normalize(l + v);
    float spec = pow(max(dot(h, n), 0.0f), shininess);
    return spec * specularIntensity * lightColor;
};