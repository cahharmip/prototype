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
};

// Every pixel shader calls this last: drains color toward gray by the frame's saturation.
float3 ApplySaturation(float3 color)
{
    float gray = dot(color, float3(0.299f, 0.587f, 0.114f)); // perceived brightness (Rec. 601)
    return lerp(float3(gray, gray, gray), color, saturation);
}

#endif
