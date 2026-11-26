#ifndef FRAME_BUFFER_HLSLI
#define FRAME_BUFFER_HLSLI

// b0: uploaded once per frame by Renderer::UpdateFrame. Must match FrameBufferData in Types.h.
// Its own file so shaders that can't include Common.hlsli (the skybox: its own t0) can still read it.
cbuffer FrameBuffer : register(b0)
{
    matrix view;
    matrix projection;
    float3 lightDirection;
    float padding;
    float4 lightColor;
    float4 ambientColor;
    float3 cameraPos;
    float saturation; // 1 = normal colors, 0 = black and white (Renderer::SetSaturation)
    float4 skyColor;     // hemisphere ambient (0 = off): facing up
    float4 groundColor;  //                              facing down
    float3 fillDirection; // fill light (0 colour = off), diffuse only
    float padding2;
    float4 fillColor;
    float4 fogColorDensity;    // R04: rgb fog colour (linear light), a density (0 = no fog)
    float4 fogSunColorFalloff; // rgb colour looking toward the sun, a how fast fog thins with height (1/m)
    float4 fogParams;          // x start distance (m), y max opacity, z sun glow sharpness
    float4 rimColorEnv;        // R05: rgb rim light colour, a sky reflection strength
    float4 materialParams;     // R05: x rim width (power), y 1 = flip the normal map's green channel
};

// Every pixel shader calls this last: drains color toward gray by the frame's saturation.
float3 ApplySaturation(float3 color)
{
    float gray = dot(color, float3(0.299f, 0.587f, 0.114f)); // perceived brightness (Rec. 601)
    return lerp(float3(gray, gray, gray), color, saturation);
}

// R04 exponential height fog (Quilez, "Better Fog"): fog is denser near the ground and thins with height; the
// amount is that density integrated along the view ray, so a far wall gets more haze than the near sand and the
// top of the stands less than their base. Looking toward the sun, the fog takes the sun's colour (in-scatter).
// Aerial perspective (空気遠近法): distance reads as depth, the background steps back, the fighters stand out.
float3 ApplyFog(float3 color, float3 worldPos)
{
    float density = fogColorDensity.a;
    if (density <= 0.0f) return color;
    float3 v = worldPos - cameraPos;
    float dist = length(v);
    float3 dir = v / max(dist, 1e-4f);
    float d = max(dist - fogParams.x, 0.0f);
    float k = dir.y * fogSunColorFalloff.a;
    float along = abs(k) > 1e-4f ? (1.0f - exp(-d * k)) / k : d; // integral of exp(-falloff * height) along the ray
    float amount = 1.0f - exp(-density * exp(-cameraPos.y * fogSunColorFalloff.a) * along);
    amount = min(amount, fogParams.y);
    float sun = pow(saturate(dot(dir, -lightDirection)), fogParams.z);
    float3 fogCol = lerp(fogColorDensity.rgb, fogSunColorFalloff.rgb, sun);
    return lerp(color, fogCol, amount);
}

#endif
