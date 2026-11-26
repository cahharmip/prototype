// R07 shading models (シェーディングモデル). One shared lighting core, compiled into one pixel shader per kind of
// surface (shader permutations, like Unreal's Default Lit / Subsurface Skin / ...):
//   LitDefaultPS.hlsl  cloth, leather, wood, bone, stone: dielectric (non-metal)
//   LitSkinPS.hlsl     #define SHADING_SKIN   light scattering under the skin
//   LitMetalPS.hlsl    #define SHADING_METAL  the colour IS the reflection, almost no diffuse
// A mesh is split into material slots (MeshRenderer::SplitIntoSlots, by a material ID map), each slot a Material
// with one of these shaders: every part runs only its own model, no per-pixel masks.
//
// Shared by all three (R05): GGX specular (Karis, "Real Shading in Unreal Engine 4", 2013), normal + specular
// maps, sky reflections from the mipped skybox, the character rim light, fog, the material debug views.
#include "Common.hlsli"
#include "Lighting.hlsli"

Texture2D normalMap : register(REG(t, SLOT_TEX_NORMAL));   // tangent-space normal map (linear data)
Texture2D specularMap : register(REG(t, SLOT_TEX_SPECULAR)); // specular colour (sRGB)
TextureCube envMap : register(REG(t, SLOT_TEX_ENV));    // the sky, with mips (blurrier = rougher)
SamplerState envSamp : register(REG(s, SLOT_SAMP_ENV));

static const float PI = 3.14159265f;

// Normal mapping without stored tangents (Schueler, "Followup: Normal Mapping Without Precomputed Tangents",
// 2013): the tangent frame is rebuilt per pixel from screen-space derivatives of position and UV, so the vertex
// format and the cooked .model files don't change. mipBias > 0 = a blurrier map (skin's diffuse).
float3 PerturbNormal(float3 N, float3 p, float2 uv, float mipBias)
{
    float3 m = normalMap.SampleBias(samp, uv, mipBias).xyz * 2.0f - 1.0f;
    if (flipNormalGreen > 0.5f) m.y = -m.y; // OpenGL vs DirectX green: Materials toggle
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

    // ---- the surface, by shading model: reflectance F0, roughness, how much diffuse, the diffuse normal ----
#if defined(SHADING_SKIN)
    // Skin: what makes skin read as skin instead of plastic or wax
    //  - a low, colourless reflectance (measured ~2.8 %), whatever the spec map says
    //  - light scatters UNDER the surface: wrap lighting, red wraps furthest (below, sunDiffuse)
    //  - the scattering softens small bumps: a blurrier normal for the diffuse only (Penner, pre-integrated skin)
    float3 f0 = skinParams.www;
    float rough = skinParams.x;
    float kd = 1.0f;
    float3 Nd = hasNormalMap > 0.5f ? normalize(lerp(N, PerturbNormal(Ng, input.worldPos, input.uv, skinParams.y), skinWrap.a)) : N;
#elif defined(SHADING_METAL)
    // Metal: no light enters metal, so (almost) no diffuse: the colour comes from what it reflects, tinted.
    // F0 = the spec map's colour (Mixamo's maps paint metal bright). A little diffuse is kept on purpose (OWN):
    // the diffuse maps carry painted scratches and dirt that would vanish with zero diffuse.
    float3 f0 = spec * specularIntensity;
    float rough = roughness;
    float kd = metalDiffuse; // "Diffuse kept" (Material::metalDiffuse)
    float3 Nd = N;
#else
    // Default (dielectric): cloth, leather, wood, bone, stone. Reflectance ~4 %; the spec map's brightness
    // makes a part smoother (polished leather vs rough cloth).
    float3 f0 = spec * specularIntensity;
    float rough = lerp(roughness, roughnessShiny, hasSpecularMap > 0.5f ? saturate(Luma709(spec) * 1.5f) : 0.0f);
    float kd = 1.0f - max(f0.r, max(f0.g, f0.b));
    float3 Nd = N;
#endif
    float a = max(rough * rough, 0.002f);
    float sun = SunVisibility(input.worldPos, Ng); // R02: geometric normal: the map's bumps don't move the shadow

    // ---- diffuse ----
    float3 hemisphere = lerp(groundColor.rgb, skyColor.rgb, saturate(Nd.y * 0.5f + 0.5f));
    float3 fill = saturate(dot(Nd, normalize(-fillDirection))) * fillColor.rgb;
#if defined(SHADING_SKIN)
    // wrap per channel, energy-normalised: (NoL + w) / (1 + w)^2 (Green, "Real-Time Approximations to Subsurface
    // Scattering", GPU Gems 1, 2004). The light/shadow edge goes soft and warm instead of a hard grey line.
    float3 w = skinWrap.rgb * skinWrap.a;
    float3 sunDiffuse = saturate((dot(Nd, L) + w) / ((1.0f + w) * (1.0f + w)));
#else
    float3 sunDiffuse = saturate(dot(Nd, L)).xxx;
#endif
    float3 diffuse = baseColor.rgb * kd * (sunDiffuse * lightColor.rgb * sun + hemisphere + ambientColor.rgb + fill);

    // ---- direct specular (the sun): D * V * F, times PI (this engine's diffuse has no 1/PI) ----
    float3 F = F_Schlick(f0, VoH);
#if defined(SHADING_SKIN)
    // two lobes, a sharp oily sheen + a broad one, averaged (dual-lobe skin specular, Jimenez et al.,
    // Activision, 2013): one single lobe is exactly the plastic hot spot
    float aSharp = max(a * 0.56f, 0.002f), aBroad = min(a * 1.7f, 1.0f);
    float lobe = 0.5f * (D_GGX(NoH, aSharp) * V_SmithApprox(NoV, NoL, aSharp) + D_GGX(NoH, aBroad) * V_SmithApprox(NoV, NoL, aBroad));
#else
    float lobe = D_GGX(NoH, a) * V_SmithApprox(NoV, NoL, a);
#endif
    float3 specular = lobe * F * NoL * lightColor.rgb * sun * PI;

    // ---- sky reflections: the reflected direction looks up the skybox; rougher = a blurrier mip ----
    uint envW, envH, mips;
    envMap.GetDimensions(0, envW, envH, mips);
    float3 R = reflect(-V, N);
    float3 env = envMap.SampleLevel(envSamp, R, rough * (float)(mips - 1)).rgb;
    float3 reflection = env * EnvBRDFApprox(f0, rough, NoV) * envStrength * lerp(0.4f, 1.0f, sun);
#if defined(SHADING_SKIN)
    reflection *= skinParams.z; // skin reflects little sky
#endif

    // ---- rim light (fighting-game character lighting): a thin edge FROM one side (above / the sun's side), on
    // the model's smooth normal: an even edge all round, or one on every bump, reads as plastic ----
    float3 rimDir = normalize(lerp(float3(0.0f, 1.0f, 0.0f), L, rimFollowSun));
    float NoVg = max(dot(Ng, V), 1e-4f);
    float side = saturate(dot(Ng, rimDir) * 0.5f + 0.5f);
    side = lerp(1.0f, side * side, rimLitSideOnly);
    float3 rimLight = rimStrength * pow(1.0f - NoVg, rimColorPower.a) * side * rimColorPower.rgb;

    // R01: no saturate (HDR). Alpha stays the texture's.
    output.RGBColor = float4(diffuse + specular + reflection + rimLight, baseColor.a);

    // material debug view (Materials panel): one ingredient on its own, no fog
    int view = debugView;
    if (view > 0)
    {
        float3 d = 0;
        if (view == 1) d = N * 0.5f + 0.5f;
        else if (view == 2) d = rough.xxx;          // dark = glossy
        else if (view == 3) d = f0;
        else if (view == 4) d = diffuse;
        else if (view == 5) d = specular;
        else if (view == 6) d = reflection;
        else if (view == 7) d = rimLight;
        else if (view == 8)                          // which shading model drew this pixel
        {
#if defined(SHADING_SKIN)
            d = float3(1.0f, 0.45f, 0.25f);          // skin: orange
#elif defined(SHADING_METAL)
            d = float3(0.25f, 0.7f, 1.0f);           // metal: blue
#else
            d = float3(0.5f, 0.5f, 0.5f);            // default: grey
#endif
        }
        output.RGBColor = float4(d, baseColor.a);
        return output;
    }
    output.RGBColor.rgb = ApplyFog(output.RGBColor.rgb, input.worldPos); // R04
    output.RGBColor.rgb = ApplySaturation(output.RGBColor.rgb);
    return output;
}
