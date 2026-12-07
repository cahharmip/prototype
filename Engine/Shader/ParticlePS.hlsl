#include "FrameBuffer.hlsli"

#ifndef DEPTH_MS
#define DEPTH_MS 0
#endif

struct ParticlePSIn
{
    float4 pos : SV_POSITION;
    float2 uvA : TEXCOORD0;
    float2 uvB : TEXCOORD1;
    float4 color : COLOR;
    float4 params : TEXCOORD2;
    float viewDepth : TEXCOORD3;
};

cbuffer ParticleConstants : register(REG(b, SLOT_CB_PARTICLE))
{
    float nearZ;
    float farZ;
    float softOn;
    float particlePad;
};

Texture2D atlas : register(REG(t, SLOT_TEX_PARTICLE));
SamplerState atlasSampler : register(REG(s, SLOT_SAMP_PARTICLE));
#if DEPTH_MS
Texture2DMS<float> sceneDepth : register(REG(t, SLOT_TEX_PARTICLE_DEPTH));
#else
Texture2D<float> sceneDepth : register(REG(t, SLOT_TEX_PARTICLE_DEPTH));
#endif

float LinearDepth(float d)
{
    return nearZ * farZ / (farZ - d * (farZ - nearZ));
}

float SceneDepthAt(float2 pixel)
{
#if DEPTH_MS
    return sceneDepth.Load(int2(pixel), 0);
#else
    return sceneDepth.Load(int3(int2(pixel), 0));
#endif
}

float4 main(ParticlePSIn input) : SV_Target
{
    float kind = input.params.w;
    bool keepColor = kind >= 2.0f;
    bool textured = (kind - (keepColor ? 2.0f : 0.0f)) >= 0.5f;

    float3 rgb;
    float a;
    if (!textured)
    {
        float across = 1.0f - abs(input.uvA.x * 2.0f - 1.0f);
        float core = across * across;
        float along = smoothstep(0.0f, 0.6f, input.uvA.y);
        a = core * along * input.color.a;
        rgb = input.color.rgb * a * 1.5f;
        float hot = max(input.color.r, max(input.color.g, input.color.b));
        rgb += hot.xxx * pow(core, 4.0f) * along * input.color.a * 0.6f;
    }
    else
    {
        float4 s = lerp(atlas.Sample(atlasSampler, input.uvA), atlas.Sample(atlasSampler, input.uvB), input.params.x);
        a = s.a * input.color.a;
        rgb = input.color.rgb * s.rgb * a;
    }

    if (input.params.z > 0.0f && softOn > 0.5f)
    {
        float scene = LinearDepth(SceneDepthAt(input.pos.xy));
        float fade = saturate((scene - input.viewDepth) * input.params.z);
        a *= fade;
        rgb *= fade;
    }

    if (!keepColor) rgb = ApplySaturation(rgb);
    rgb = min(max(rgb, 0.0f), 64.0f);
    return float4(rgb, a * (1.0f - input.params.y));
}
