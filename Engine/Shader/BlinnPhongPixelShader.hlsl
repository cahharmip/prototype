// The lit shader of every textured mesh (the name is historical: since R05 it is GGX, not Blinn-Phong).
// R05 materials, the model modern engines use (Karis, "Real Shading in Unreal Engine 4", SIGGRAPH 2013):
//   GGX specular (Trowbridge-Reitz D, Smith visibility, Schlick Fresnel) + normal map + specular map
//   + sky reflections (image-based light from the skybox cubemap) + a rim light for the characters.
// Mixamo gives the older specular workflow (diffuse / specular / normal), not metal / roughness: the specular
// map is used as the reflectance colour (F0), and as a mask between a dull and a shiny roughness.
#include "Common.hlsli"
#include "Lighting.hlsli"

Texture2D normalMap : register(t2);   // tangent-space normal map (linear data)
Texture2D specularMap : register(t3); // specular colour (sRGB)
TextureCube envMap : register(t4);    // the sky, with mips (blurrier = rougher)
SamplerState envSamp : register(s4);

static const float PI = 3.14159265f;

// Normal mapping without stored tangents (Schueler, "Followup: Normal Mapping Without Precomputed Tangents",
// 2013): the tangent frame is rebuilt per pixel from screen-space derivatives of position and UV, so the vertex
// format and the cooked .model files don't change.
float3 PerturbNormal(float3 N, float3 p, float2 uv)
{
    float3 m = normalMap.Sample(samp, uv).xyz * 2.0f - 1.0f;
    if (materialParams.y > 0.5f) m.y = -m.y; // OpenGL vs DirectX green: F1 > Materials toggle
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

// height-correlated Smith visibility, the cheap form (Hammon / UE4): already divided by 4 NoL NoV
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

// how much of the sky a surface reflects, by roughness and view angle, without a lookup texture
// (Karis, "Physically Based Shading on Mobile", 2014)
float3 EnvBRDFApprox(float3 f0, float rough, float NoV)
{
    const float4 c0 = float4(-1.0f, -0.0275f, -0.572f, 0.022f);
    const float4 c1 = float4(1.0f, 0.0425f, 1.04f, -0.04f);
    float4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28f * NoV)) * r.x + r.y;
    float2 AB = float2(-1.04f, 1.04f) * a004 + r.zw;
    return f0 * AB.x + AB.y;
}

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;
    float4 baseColor = SampleBaseColor(input.uv, input.color);

    float3 Ng = normalize(input.normal);
    float3 N = hasNormalMap > 0.5f ? PerturbNormal(Ng, input.worldPos, input.uv) : Ng;
    float3 V = normalize(cameraPos - input.worldPos);
    float3 L = normalize(-lightDirection);
    float3 H = normalize(L + V);
    float NoL = saturate(dot(N, L));
    float NoV = max(dot(N, V), 1e-4f);
    float NoH = saturate(dot(N, H));
    float VoH = saturate(dot(V, H));

    // surface: reflectance colour + roughness (spec map bright = polished: smoother)
    float3 f0 = reflectance.xxx;
    float rough = roughness;
    if (hasSpecularMap > 0.5f)
    {
        float3 s = specularMap.Sample(samp, input.uv).rgb;
        f0 = s;
        rough = lerp(roughness, roughnessShiny, saturate(dot(s, float3(0.2126f, 0.7152f, 0.0722f)) * 1.5f));
    }
    f0 *= specularIntensity;
    float a = max(rough * rough, 0.002f);

    float sun = SunVisibility(input.worldPos, Ng); // R02: geometric normal: the map's bumps don't move the shadow

    // diffuse: what isn't reflected. OWN tweak: only half the reflectance is taken away, because Mixamo's diffuse
    // maps already paint metal dark-ish; full energy conservation turned the armour nearly black.
    float kd = 1.0f - 0.5f * max(f0.r, max(f0.g, f0.b));
    float3 hemisphere = lerp(groundColor.rgb, skyColor.rgb, saturate(N.y * 0.5f + 0.5f));
    float3 fill = saturate(dot(N, normalize(-fillDirection))) * fillColor.rgb;
    float3 diffuse = baseColor.rgb * kd * (NoL * lightColor.rgb * sun + hemisphere + ambientColor.rgb + fill);

    // direct specular (the sun): D * V * F, times PI because this engine's diffuse has no 1/PI (lights are unitless)
    float3 F = F_Schlick(f0, VoH);
    float3 specular = D_GGX(NoH, a) * V_SmithApprox(NoV, NoL, a) * F * NoL * lightColor.rgb * sun * PI;

    // sky reflections: the reflected direction looks up the skybox; rougher = a blurrier mip
    uint w, h, mips;
    envMap.GetDimensions(0, w, h, mips);
    float3 R = reflect(-V, N);
    float3 env = envMap.SampleLevel(envSamp, R, rough * (float)(mips - 1)).rgb;
    float3 reflection = env * EnvBRDFApprox(f0, rough, NoV) * rimColorEnv.a * lerp(0.4f, 1.0f, sun);

    // rim light (fighting-game character lighting): a thin bright edge where the surface turns away from the
    // camera, so the silhouette separates from any background. It comes FROM a side (above, or the sun's side):
    // an even edge all round the body reads as plastic / a toy, a one-sided edge reads as a back light.
    float3 rimDir = normalize(lerp(float3(0.0f, 1.0f, 0.0f), L, rimSide.x));
    float side = saturate(dot(N, rimDir) * 0.5f + 0.5f);
    side = lerp(1.0f, side * side, rimSide.y);
    float rim = rimStrength * pow(1.0f - NoV, rimColorPower.a) * side;
    float3 rimLight = rim * rimColorPower.rgb;

    // R01: no saturate (HDR). Alpha stays the texture's.
    output.RGBColor = float4(diffuse + specular + reflection + rimLight, baseColor.a);
    // material debug view (F1 / Look-dev > Materials): one ingredient on its own, no fog
    int view = (int)materialParams.z;
    if (view > 0)
    {
        float3 d = 0;
        if (view == 1) d = N * 0.5f + 0.5f;                  // normals (with the map)
        else if (view == 2) d = rough.xxx;                   // roughness: dark = glossy
        else if (view == 3) d = f0;                          // reflectance (F0)
        else if (view == 4) d = diffuse;
        else if (view == 5) d = specular;                    // the sun's highlight
        else if (view == 6) d = reflection;                  // the sky's reflection
        else if (view == 7) d = rimLight;
        output.RGBColor = float4(d, baseColor.a);
        return output;
    }
    output.RGBColor.rgb = ApplyFog(output.RGBColor.rgb, input.worldPos); // R04
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
};
