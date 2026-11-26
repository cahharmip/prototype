#include "FrameBuffer.hlsli"

TextureCube skyTex : register(REG(t, SLOT_TEX_BASE));
SamplerState skySamp : register(REG(s, SLOT_SAMP_BASE));

struct SKYBOX_PS_INPUT
{
    float4 position : SV_POSITION;
    float3 direction : TEXCOORD0;
};

float4 main(SKYBOX_PS_INPUT input) : SV_Target
{
    float4 color = skyTex.Sample(skySamp, normalize(input.direction));
    // R04: the sky as if 300 m away, so the horizon sinks into the same haze as the far stands
    color.rgb = ApplyFog(color.rgb, cameraPos + normalize(input.direction) * 300.0f);
    color.rgb = ApplySaturation(color.rgb);
    return color;
};
