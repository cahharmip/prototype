cbuffer MaterialBuffer : register(REG(b, SLOT_CB_MATERIAL))
{
    float specularIntensity;
    float roughness;
    float roughnessShiny;
    float rimStrength;
    float hasNormalMap;
    float hasSpecularMap;
    float reflectance;
    float padding0;
    float4 rimColorPower;
    float rimFollowSun;
    float rimLitSideOnly;
    float metalDiffuse;
    float flipNormalGreen;
    float4 skinWrap;
    float4 skinParams;
};

float4 Lambert(float3 normal, float3 lightDir, float4 lightColor)
{
    float3 n = normalize(normal);
    float3 l = normalize(-lightDir);
    float diff = saturate(dot(n, l));
    return diff * lightColor;
};

Texture2D shadowMap : register(REG(t, SLOT_TEX_SHADOW));
SamplerComparisonState shadowSamp : register(REG(s, SLOT_SAMP_SHADOW));
cbuffer ShadowBuffer : register(REG(b, SLOT_CB_SHADOW))
{
    matrix lightViewProj;
    float shadowTexel;
    float shadowStrength;
    float shadowNormalOffset;
    float shadowDepthBias;
    int shadowPcfRadius;
    float3 shadowPad;
};

float SunVisibility(float3 worldPos, float3 normal)
{
    if (shadowStrength <= 0.0f) return 1.0f;
    float3 n = normalize(normal);
    float4 lp = mul(float4(worldPos + n * shadowNormalOffset, 1.0f), lightViewProj);
    float2 uv = lp.xy * float2(0.5f, -0.5f) + 0.5f;
    float depth = lp.z - shadowDepthBias;
    if (depth > 1.0f) return 1.0f;

    float sum = 0.0f;
    [loop] for (int y = -shadowPcfRadius; y <= shadowPcfRadius; ++y)
        [loop] for (int x = -shadowPcfRadius; x <= shadowPcfRadius; ++x)
            sum += shadowMap.SampleCmpLevelZero(shadowSamp, uv + float2(x, y) * shadowTexel, depth);
    float side = 2.0f * shadowPcfRadius + 1.0f;
    float lit = sum / (side * side);
    return lerp(1.0f, lit, shadowStrength);
}
