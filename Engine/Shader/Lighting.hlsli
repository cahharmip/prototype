//include this in any PS that needs lighting

cbuffer MaterialBuffer : register(REG(b, SLOT_CB_MATERIAL)) // must match MaterialBufferData (Types.h)
{
    float shininess;
    float specularIntensity;
    float roughness;      // R05: dull parts (or everywhere without a specular map)
    float roughnessShiny; // R05: where the specular map is bright
    float rimStrength;
    float hasNormalMap;
    float hasSpecularMap;
    float reflectance;    // F0 without a specular map
    float4 rimColorPower; // rgb rim colour, a width power
    float rimFollowSun;
    float rimLitSideOnly;
    float metalDiffuse;
    float flipNormalGreen;
    float4 skinWrap;      // R06: rgb wrap per channel, a skin amount
    float4 skinParams;    // R06: x roughness, y diffuse normal blur (mips), z sky scale, w F0
};

//Lambert diffuse
float4 Lambert(float3 normal, float3 lightDir, float4 lightColor)
{
    float3 n = normalize(normal);
    float3 l = normalize(-lightDir);
    float diff = saturate(dot(n, l));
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
// R02 shadow map (ShadowMap.cpp): t1 depth from the sun, s1 comparison sampler, b4 its matrix + settings
Texture2D shadowMap : register(REG(t, SLOT_TEX_SHADOW));
SamplerComparisonState shadowSamp : register(REG(s, SLOT_SAMP_SHADOW));
cbuffer ShadowBuffer : register(REG(b, SLOT_CB_SHADOW))
{
    matrix lightViewProj;
    float shadowTexel;
    float shadowStrength;     // 0 = no shadow map this frame (title scene: the buffer is never set -> 0)
    float shadowNormalOffset; // world units
    float shadowDepthBias;
    int shadowPcfRadius;
    float3 shadowPad;
};

// 1 = fully lit by the sun, 0 = fully blocked. (2r+1)^2 hardware-filtered taps: a soft penumbra (PCF).
float SunVisibility(float3 worldPos, float3 normal)
{
    if (shadowStrength <= 0.0f) return 1.0f;
    float3 n = normalize(normal);
    // normal offset: look the depth up a little off the surface, so it doesn't shadow itself (acne)
    float4 lp = mul(float4(worldPos + n * shadowNormalOffset, 1.0f), lightViewProj);
    float2 uv = lp.xy * float2(0.5f, -0.5f) + 0.5f;
    float depth = lp.z - shadowDepthBias;
    if (depth > 1.0f) return 1.0f; // past the far end of the sun's box

    float sum = 0.0f;
    [loop] for (int y = -shadowPcfRadius; y <= shadowPcfRadius; ++y)
        [loop] for (int x = -shadowPcfRadius; x <= shadowPcfRadius; ++x)
            sum += shadowMap.SampleCmpLevelZero(shadowSamp, uv + float2(x, y) * shadowTexel, depth);
    float side = 2.0f * shadowPcfRadius + 1.0f;
    float lit = sum / (side * side);
    return lerp(1.0f, lit, shadowStrength);
}
