// the post passes' constants: must match PostProcess::Constants (static_asserts there)
#include "ShaderSlots.hlsli"
cbuffer PostBuffer : register(REG(b, SLOT_CB_POST))
{
    float exposure;      // 2^EV
    int op;              // tone map: 0 clamp, 1 ACES (Hill fit), 2 Khronos PBR Neutral
    float bloomIntensity;
    float bloomThreshold;
    float2 srcTexel;     // 1 / size of the texture being read
    float bloomRadius;
    int firstPass;
    float temperature;
    float contrast;
    float saturation;
    float vignette;
    float4 shadowTint;
    float4 highlightTint;
    int gradeOn;
    int debugView;      // 0 final, 1 no post, 2 bloom only, 3 exposure false colour, 4 luminance, 5 focus blur, 6 shafts
    float2 sunUv;       // R08: the sun on screen (0..1, may be outside)
    float sunVisible;   //      0 = no shafts (behind the camera / no scene camera this frame)
    float shaftIntensity;
    float shaftDecay;
    float shaftDensity;
    float shaftThreshold;
    float shaftSourceDepth;
    float focusDistance; // metres from the camera to the fighters
    float focusRange;
    float4 shaftColor;
    float farBlurDistance;
    float maxBlurPx;
    float nearZ;
    float farZ;
    float grain;
    float chroma;
    float time;
    int dofOn;
    float2 halfTexel;
    float2 postPad;
    float echoStrength;  // D-45 screen-edge echo (EdgeEcho*PS), this frame's step: 0 = off
    float echoPersistence;
    float echoPush;
    float echoWobble;
    float echoInner;
    float echoOuter;
    float echoMix;
    int echoFirst;       // 1 = no history yet: start from this frame
    float3 echoTint;
    float echoStreaks;   // 0 even ring .. 1 broken into drifting rays
    float rayCount;      // the echo's wind rays and gusts (EdgeEcho in PostProcess.h says what each one is)
    float rayDrift;
    float rayContrast;
    float rayCut;
    float rayDetail;
    float rayDetailScale;
    float rayDetailSpeed;
    float gustWaves;
    float gustSpeed;
    float gustDetail;
    float gustDetailWaves;
    float gustDetailSpeed;
};

SamplerState linearClamp : register(REG(s, SLOT_SAMP_POST));

// R08: the scene's depth buffer, bound at t4 for every post pass (multisampled when MSAA is on: sample 0 read)
#if DEPTH_MS
Texture2DMS<float> sceneDepth : register(REG(t, SLOT_TEX_POST_DEPTH));
float LoadDepth(int2 p) { return sceneDepth.Load(p, 0); }
#else
Texture2D<float> sceneDepth : register(REG(t, SLOT_TEX_POST_DEPTH));
float LoadDepth(int2 p) { return sceneDepth.Load(int3(p, 0)); }
#endif
// depth buffer value (0..1, perspective) -> metres from the camera
float LinearDepth(float d) { return nearZ * farZ / (farZ - d * (farZ - nearZ)); }
// how out of focus a distance is (0 sharp .. 1 full blur): far only, the fighters + focusRange stay sharp
float FarBlur(float metres) { return dofOn ? saturate((metres - focusDistance - focusRange) / farBlurDistance) : 0.0f; }

float Luma(float3 c) { return dot(c, float3(0.2126f, 0.7152f, 0.0722f)); } // Rec. 709, linear light

struct FullscreenOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
};
