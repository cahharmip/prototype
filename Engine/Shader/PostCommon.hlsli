#include "ShaderSlots.hlsli"
cbuffer PostBuffer : register(REG(b, SLOT_CB_POST))
{
    float exposure;
    int op;
    float bloomIntensity;
    float bloomThreshold;
    float2 srcTexel;
    float bloomRadius;
    int firstPass;
    float temperature;
    float contrast;
    float saturation;
    float vignette;
    float4 shadowTint;
    float4 highlightTint;
    int gradeOn;
    int debugView;
    float2 sunUv;
    float sunVisible;
    float shaftIntensity;
    float shaftDecay;
    float shaftDensity;
    float shaftThreshold;
    float shaftSourceDepth;
    float focusDistance;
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
    float echoStrength;
    float echoPersistence;
    float echoPush;
    float echoWobble;
    float echoInner;
    float echoOuter;
    float echoMix;
    int echoFirst;
    float3 echoTint;
    float echoStreaks;
    float rayCount;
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

#if DEPTH_MS
Texture2DMS<float> sceneDepth : register(REG(t, SLOT_TEX_POST_DEPTH));
float LoadDepth(int2 p) { return sceneDepth.Load(p, 0); }
#else
Texture2D<float> sceneDepth : register(REG(t, SLOT_TEX_POST_DEPTH));
float LoadDepth(int2 p) { return sceneDepth.Load(int3(p, 0)); }
#endif
float LinearDepth(float d) { return nearZ * farZ / (farZ - d * (farZ - nearZ)); }
float FarBlur(float metres) { return dofOn ? saturate((metres - focusDistance - focusRange) / farBlurDistance) : 0.0f; }

float Luma(float3 c) { return dot(c, float3(0.2126f, 0.7152f, 0.0722f)); }

struct FullscreenOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
};
