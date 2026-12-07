#include "Common.hlsli"
#include "Lighting.hlsli"

Texture2D normalMap : register(REG(t, SLOT_TEX_NORMAL));
Texture2D specularMap : register(REG(t, SLOT_TEX_SPECULAR));
TextureCube envMap : register(REG(t, SLOT_TEX_ENV));
SamplerState envSamp : register(REG(s, SLOT_SAMP_ENV));

static const float PI = 3.14159265f;

float3 PerturbNormal(float3 N, float3 p, float2 uv, float mipBias)
{
    float3 m = normalMap.SampleBias(samp, uv, mipBias).xyz * 2.0f - 1.0f;
    if (flipNormalGreen > 0.5f) m.y = -m.y;
    float3 dp1 = ddx(p), dp2 = ddy(p);
    float2 duv1 = ddx(uv), duv2 = ddy(uv);
    float3 dp2perp = cross(dp2, N);
    float3 dp1perp = cross(N, dp1);
    float3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-12f));
    return normalize(mul(m, float3x3(T * invmax, B * invmax, N)));
}

float D_GGX(float NoH, float a)
{
    float a2 = a * a;
    float d = (NoH * a2 - NoH) * NoH + 1.0f;
    return a2 / (PI * d * d);
}

float V_SmithApprox(float NoV, float NoL, float a)
{
    float v = NoL * (NoV * (1.0f - a) + a);
    float l = NoV * (NoL * (1.0f - a) + a);
    return 0.5f / (v + l + 1e-5f);
}

float3 F_Schlick(float3 f0, float VoH)
{
    return f0 + (1.0f - f0) * pow(1.0f - VoH, 5.0f);
}

float3 EnvBRDFApprox(float3 f0, float rough, float NoV)
{
    const float4 c0 = float4(-1.0f, -0.0275f, -0.572f, 0.022f);
    const float4 c1 = float4(1.0f, 0.0425f, 1.04f, -0.04f);
    float4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28f * NoV)) * r.x + r.y;
    float2 AB = float2(-1.04f, 1.04f) * a004 + r.zw;
    return f0 * AB.x + AB.y;
}

float Luma709(float3 c) { return dot(c, float3(0.2126f, 0.7152f, 0.0722f)); }

PS_OUTPUT ShadeLit(PS_INPUT input)
{
    DitherFade(input.position.xy);
    PS_OUTPUT output;
    float4 baseColor = SampleBaseColor(input.uv, input.color);

    float3 Ng = normalize(input.normal);
    float3 N = hasNormalMap > 0.5f ? PerturbNormal(Ng, input.worldPos, input.uv, 0.0f) : Ng;
    float3 V = normalize(cameraPos - input.worldPos);
    float3 L = normalize(-lightDirection);
    float3 H = normalize(L + V);
    float NoL = saturate(dot(N, L));
    float NoV = max(dot(N, V), 1e-4f);
    float NoH = saturate(dot(N, H));
    float VoH = saturate(dot(V, H));
    float3 spec = hasSpecularMap > 0.5f ? specularMap.Sample(samp, input.uv).rgb : reflectance.xxx;

#if defined(SHADING_SKIN)
    float3 f0 = skinParams.www;
    float rough = skinParams.x;
    float kd = 1.0f;
    float3 Nd = hasNormalMap > 0.5f ? normalize(lerp(N, PerturbNormal(Ng, input.worldPos, input.uv, skinParams.y), skinWrap.a)) : N;
#elif defined(SHADING_METAL)
    float3 f0 = spec * specularIntensity;
    float rough = roughness;
    float kd = metalDiffuse;
    float3 Nd = N;
#else
    float3 f0 = spec * specularIntensity;
    float rough = lerp(roughness, roughnessShiny, hasSpecularMap > 0.5f ? saturate(Luma709(spec) * 1.5f) : 0.0f);
    float kd = 1.0f - max(f0.r, max(f0.g, f0.b));
    float3 Nd = N;
#endif
    float a = max(rough * rough, 0.002f);
    float sun = SunVisibility(input.worldPos, Ng);

    float3 hemisphere = lerp(groundColor.rgb, skyColor.rgb, saturate(Nd.y * 0.5f + 0.5f));
    float3 fill = saturate(dot(Nd, normalize(-fillDirection))) * fillColor.rgb;
#if defined(SHADING_SKIN)
    float3 w = skinWrap.rgb * skinWrap.a;
    float3 sunDiffuse = saturate((dot(Nd, L) + w) / ((1.0f + w) * (1.0f + w)));
#else
    float3 sunDiffuse = saturate(dot(Nd, L)).xxx;
#endif
    float3 diffuse = baseColor.rgb * kd * (sunDiffuse * lightColor.rgb * sun + hemisphere + ambientColor.rgb + fill);

    float3 F = F_Schlick(f0, VoH);
#if defined(SHADING_SKIN)
    float aSharp = max(a * 0.56f, 0.002f), aBroad = min(a * 1.7f, 1.0f);
    float lobe = 0.5f * (D_GGX(NoH, aSharp) * V_SmithApprox(NoV, NoL, aSharp) + D_GGX(NoH, aBroad) * V_SmithApprox(NoV, NoL, aBroad));
#else
    float lobe = D_GGX(NoH, a) * V_SmithApprox(NoV, NoL, a);
#endif
    float3 specular = lobe * F * NoL * lightColor.rgb * sun * PI;

    uint envW, envH, mips;
    envMap.GetDimensions(0, envW, envH, mips);
    float3 R = reflect(-V, N);
    float3 env = envMap.SampleLevel(envSamp, R, rough * (float)(mips - 1)).rgb;
    float3 reflection = env * EnvBRDFApprox(f0, rough, NoV) * envStrength * lerp(0.4f, 1.0f, sun);
#if defined(SHADING_SKIN)
    reflection *= skinParams.z;
#endif

    float3 rimDir = normalize(lerp(float3(0.0f, 1.0f, 0.0f), L, rimFollowSun));
    float NoVg = max(dot(Ng, V), 1e-4f);
    float side = saturate(dot(Ng, rimDir) * 0.5f + 0.5f);
    side = lerp(1.0f, side * side, rimLitSideOnly);
    float3 rimLight = rimStrength * pow(1.0f - NoVg, rimColorPower.a) * side * rimColorPower.rgb;

    output.RGBColor = float4(diffuse + specular + reflection + rimLight, baseColor.a);

    int view = debugView;
    if (view > 0)
    {
        float3 d = 0;
        if (view == 1) d = N * 0.5f + 0.5f;
        else if (view == 2) d = rough.xxx;
        else if (view == 3) d = f0;
        else if (view == 4) d = diffuse;
        else if (view == 5) d = specular;
        else if (view == 6) d = reflection;
        else if (view == 7) d = rimLight;
        else if (view == 8)
        {
#if defined(SHADING_SKIN)
            d = float3(1.0f, 0.45f, 0.25f);
#elif defined(SHADING_METAL)
            d = float3(0.25f, 0.7f, 1.0f);
#else
            d = float3(0.5f, 0.5f, 0.5f);
#endif
        }
        output.RGBColor = float4(d, baseColor.a);
        return output;
    }
    output.RGBColor.rgb = ApplyFog(output.RGBColor.rgb, input.worldPos);
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
}
