#include "FrameBuffer.hlsli"

struct ParticlePSIn
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
};

// Procedural spark streak, no texture: bright, thin core across the width, a hot head and a fading tail.
float4 main(ParticlePSIn input) : SV_Target
{
    float across = 1.0f - abs(input.uv.x * 2.0f - 1.0f); // 0 at the edges, 1 in the middle
    float core = across * across; // thin bright core
    float along = smoothstep(0.0f, 0.6f, input.uv.y); // tail fades in toward the head

    float a = core * along * input.color.a;
    float3 rgb = input.color.rgb * a * 1.5f; // a bit over 1 so the core reads as glowing
    float hot = max(input.color.r, max(input.color.g, input.color.b)); // R03: the core as bright as the spark
    rgb += hot.xxx * pow(core, 4.0f) * along * input.color.a * 0.6f; // white-hot center
    rgb = ApplySaturation(rgb);
    return float4(rgb, a); // additive blend: premultiplied color
}
