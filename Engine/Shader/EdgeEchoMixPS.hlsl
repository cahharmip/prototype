// Screen-edge echo, step 2 (full res): the echo replaces the scene toward the screen edges only. The centre, where
// the fight is, stays this frame's sharp image. Out = the scene the rest of the post (depth of field, bloom, tone
// map) works on, so the echo gets the same look as everything else.
#include "PostCommon.hlsli"
Texture2D<float4> scene : register(REG(t, SLOT_TEX_POST_IN0));   // this frame's HDR scene (full res)
Texture2D<float4> history : register(REG(t, SLOT_TEX_POST_IN1)); // the echo (EdgeEchoPS, half res)

static const float kRayCells = 48.0f;     // rays around the screen: thin enough to read as lines, not as wedges
static const float kRayDrift = 1.5f;      // cells per second the rays drift round (the wind shifts)

float Hash1(float x) { return frac(sin(x * 127.1f) * 43758.5453f); }
// smooth 1D value noise, repeating every `period` cells: the ring of rays closes with no seam at the left edge
float Noise1(float x, float period)
{
    float i = floor(x), f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    float a = i - period * floor(i / period), b = a + 1.0f == period ? 0.0f : a + 1.0f; // wrap (negative x too)
    return lerp(Hash1(a), Hash1(b), f);
}

float4 main(FullscreenOut i) : SV_Target
{
    float3 now = scene.Load(int3(i.pos.xy, 0)).rgb;
    float2 q = (i.uv - 0.5f) * 2.0f;
    // 0 in the middle, 1 at the middle of each edge, ~1.4 in the corners: follows the screen's shape
    float r = length(q);
    float k = smoothstep(echoInner, echoOuter, r) * echoStrength * echoMix;
    // wind lines: the echo comes through in rays around the centre that drift slowly, so the trails read as air
    // rushing past rather than an even blur. Two octaves, one each way: no visible rotation of the whole ring.
    float around = (atan2(q.y, q.x) / 6.2831853f + 0.5f) * kRayCells;
    float rays = Noise1(around + time * kRayDrift, kRayCells) * 0.6f + Noise1(around * 3.0f - time * kRayDrift * 1.3f, kRayCells * 3.0f) * 0.4f;
    k *= lerp(1.0f, saturate(rays * 1.8f - 0.25f), echoStreaks);
    float3 echo = history.SampleLevel(linearClamp, i.uv, 0).rgb * echoTint;
    return float4(lerp(now, echo, k), 1.0f);
}
