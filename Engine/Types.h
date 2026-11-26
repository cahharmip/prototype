#pragma once
#include "pch.h"
#include <cstddef> // offsetof
#include "Shader/ShaderSlots.hlsli"

struct SubMesh {
	std::string meshname;				
	int materialindex = 0;					
	unsigned int vertexBase = 0;			
	unsigned int vertexNum  = 0;				
	unsigned int indexBase = 0;
	unsigned int indexNum = 0;
	std::string	 mtrlname;				
	int slot = 0; // R07 material slot (0 = the base material): which Material / shading model draws it
};

struct WEIGHT {
	std::string bonename;				
	std::string meshname;				
	float weight = 0.0f;						
	int	vertexindex = 0;					
};

//-------------------
struct VERTEX
{
	DirectX::XMFLOAT3 position;
	DirectX::XMFLOAT2 uv;
	DirectX::XMFLOAT4 color;
	DirectX::XMFLOAT3 normal;
	int boneIndex[4];
	float boneWeight[4];
};

struct Bone
{
	int			idx = 0;
	std::string bonename;
	std::string meshname;
	std::string armaturename;
	DirectX::XMFLOAT4X4 matrix{};
	DirectX::XMFLOAT4X4 animationMatrix{};
	DirectX::XMFLOAT4X4 offsetMatrix{};
	std::vector<WEIGHT> weights;
};

struct BoneTransform
{
	DirectX::XMFLOAT3 position;
	DirectX::XMFLOAT4 rotation; //quatenion
	DirectX::XMFLOAT3 scale;
};

static constexpr int MAX_BONES = MAX_SKIN_BONES; // R09b: ShaderSlots.hlsli, the same number the HLSL uses

struct BoneConstantBufferData
{
	DirectX::XMFLOAT4X4 bones[MAX_BONES]; // is the guard (sizeof here can't see the HLSL side)
};
// the C++ array and Common.hlsli's BoneBuffer both use MAX_SKIN_BONES (ShaderSlots.hlsli): that shared #define

class BoneNode
{
public:
	std::string nodeName;
	BoneNode* m_parent{};
	DirectX::XMFLOAT4X4 bindLocal{};
	std::vector<std::unique_ptr<BoneNode>> m_children{};

	void Addchild(std::unique_ptr<BoneNode> child) {

		m_children.push_back(std::move(child));
	}
};

// The constant buffers shared with HLSL. Slots: Engine/Shader/ShaderSlots.hlsli. Each struct is mirrored by a
// cbuffer; the static_asserts below pin the byte offsets the HLSL packing rules give (16-byte registers, a float3
// followed by a float shares one register), so a field added on one side only stops the build.

// SLOT_CB_FRAME - one per view (FrameBuffer.hlsli)
struct FrameBufferData
{
	DirectX::XMFLOAT4X4 view;
	DirectX::XMFLOAT4X4 projection;
	DirectX::XMFLOAT3 lightDir;
	float saturation;              // 1 = normal colours, 0 = black and white (slow-mo, player down)
	DirectX::XMFLOAT4 lightColor;
	DirectX::XMFLOAT4 ambientColor;
	DirectX::XMFLOAT3 cameraPos;
	int debugView;                 // material debug view (0 = lit), see LitCommon.hlsli
	DirectX::XMFLOAT4 skyColor;    // hemisphere ambient: what a surface facing up gets
	DirectX::XMFLOAT4 groundColor; // ... facing down (in between: blended by the normal's height)
	DirectX::XMFLOAT3 fillDir;     // a second, dimmer directional light (diffuse only)
	float envStrength;             // sky reflections (0 = none: the title has no sky)
	DirectX::XMFLOAT4 fillColor;
	// R04 height fog (0 density = off): colour.rgb + density, sun-side colour.rgb + height falloff,
	// x start distance, y max opacity, z sun glow sharpness
	DirectX::XMFLOAT4 fogColorDensity;
	DirectX::XMFLOAT4 fogSunColorFalloff;
	DirectX::XMFLOAT4 fogParams;
};
static_assert(sizeof(FrameBufferData) % 16 == 0, "cbuffer size must be a multiple of 16");
static_assert(offsetof(FrameBufferData, lightDir) == 128 && offsetof(FrameBufferData, saturation) == 140);
static_assert(offsetof(FrameBufferData, cameraPos) == 176 && offsetof(FrameBufferData, debugView) == 188);
static_assert(offsetof(FrameBufferData, fillDir) == 224 && offsetof(FrameBufferData, envStrength) == 236);
static_assert(offsetof(FrameBufferData, fogParams) == 288 && sizeof(FrameBufferData) == 304);

// SLOT_CB_OBJECT - one per object
struct ObjectBufferData
{
	DirectX::XMFLOAT4X4 world;
	float fade = 1.0f;          // R11b: 1 = solid, lower = that share of pixels dithered away (Common.hlsli DitherFade)
	float objectPadding[3] = {};
};
static_assert(sizeof(ObjectBufferData) == 80);
static_assert(offsetof(ObjectBufferData, fade) == 64);

// SLOT_CB_MATERIAL - one per Material (Lighting.hlsli)
struct MaterialBufferData
{
	float specularIntensity;
	float roughness;        // R05: GGX roughness where the specular map is dark (or everywhere without one)
	float roughnessShiny;   //      ... where the specular map is bright (polished leather, teeth)
	float rimStrength;      //      character rim light (0 = none: the arena)
	float hasNormalMap;     //      1 = SLOT_TEX_NORMAL holds a normal map
	float hasSpecularMap;   //      1 = SLOT_TEX_SPECULAR holds a specular map
	float reflectance;      //      F0 without a specular map (0.04 = most non-metals)
	float padding0;         // R09b: was the Blinn-Phong shininess, read by nothing since R05
	DirectX::XMFLOAT4 rimColorPower; // rgb rim colour (linear), a width power (higher = thinner)
	float rimFollowSun;     // 0 = the rim comes from above, 1 = from the sun's side
	float rimLitSideOnly;   // 0 = all round the silhouette, 1 = only on the lit side
	float metalDiffuse;     // Metal model: diffuse kept for painted scratches / dirt
	float flipNormalGreen;  // 1 = the normal map is OpenGL-style (green up): flip it
	DirectX::XMFLOAT4 skinWrap;      // R06: rgb how far light wraps past the terminator per channel (SSS), a amount
	DirectX::XMFLOAT4 skinParams;    // R06: x roughness, y diffuse normal blur (mips), z sky reflection scale, w F0
};
static_assert(sizeof(MaterialBufferData) == 96);
static_assert(offsetof(MaterialBufferData, rimColorPower) == 32 && offsetof(MaterialBufferData, rimFollowSun) == 48);
static_assert(offsetof(MaterialBufferData, flipNormalGreen) == 60 && offsetof(MaterialBufferData, skinWrap) == 64);