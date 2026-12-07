#ifndef FRAME_BUFFER_HLSLI
#define FRAME_BUFFER_HLSLI
#include "ShaderSlots.hlsli"

cbuffer FrameBuffer : register(REG(b, SLOT_CB_FRAME))
{
    matrix view;
    matrix projection;
    float3 lightDirection;
    float saturation;
    float4 lightColor;
    float4 ambientColor;
    float3 cameraPos;
    int debugView;
    float4 skyColor;
    float4 groundColor;
    float3 fillDirection;
    float envStrength;
    float4 fillColor;
    float4 fogColorDensity;
    float4 fogSunColorFalloff;
    float4 fogParams;
};

float3 ApplySaturation(float3 color)
{
    float gray = dot(color, float3(0.299f, 0.587f, 0.114f));
    return lerp(float3(gray, gray, gray), color, saturation);
}

float3 ApplyFog(float3 color, float3 worldPos)
{
    float density = fogColorDensity.a;
    if (density <= 0.0f) return color;
    float3 v = worldPos - cameraPos;
    float dist = length(v);
    float3 dir = v / max(dist, 1e-4f);
    float d = max(dist - fogParams.x, 0.0f);
    float k = dir.y * fogSunColorFalloff.a;
    float along = abs(k) > 1e-4f ? (1.0f - exp(-d * k)) / k : d;
    float amount = 1.0f - exp(-density * exp(-cameraPos.y * fogSunColorFalloff.a) * along);
    amount = min(amount, fogParams.y);
    float sun = pow(saturate(dot(dir, -lightDirection)), fogParams.z);
    float3 fogCol = lerp(fogColorDensity.rgb, fogSunColorFalloff.rgb, sun);
    return lerp(color, fogCol, amount);
}

#endif
