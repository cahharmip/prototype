// R08 half-res prep: the scene's colour (2x2 averaged by one bilinear tap) + its distance in metres in alpha.
// Depth of field and light shafts both work on this smaller copy (a quarter of the pixels).
#include "PostCommon.hlsli"
Texture2D scene : register(REG(t, SLOT_TEX_POST_IN0));

float4 main(FullscreenOut i) : SV_Target
{
    float3 c = scene.SampleLevel(linearClamp, i.uv, 0).rgb;
    float metres = LinearDepth(LoadDepth(int2(i.pos.xy * 2.0f)));
    return float4(c, metres);
}
