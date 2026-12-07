#pragma once
#include "pch.h"
#include <cstddef>
#include "Shader/ShaderSlots.hlsli"

struct SubMesh {
	std::string meshname;				
	int materialindex = 0;					
	unsigned int vertexBase = 0;			
	unsigned int vertexNum  = 0;				
	unsigned int indexBase = 0;
	unsigned int indexNum = 0;
	std::string	 mtrlname;				
	int slot = 0;
};

struct WEIGHT {
	std::string bonename;				
	std::string meshname;				
	float weight = 0.0f;						
	int	vertexindex = 0;					
};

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
	DirectX::XMFLOAT4 rotation;
	DirectX::XMFLOAT3 scale;
};

static constexpr int MAX_BONES = MAX_SKIN_BONES;

struct BoneConstantBufferData
{
	DirectX::XMFLOAT4X4 bones[MAX_BONES];
};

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

struct FrameBufferData
{
	DirectX::XMFLOAT4X4 view;
	DirectX::XMFLOAT4X4 projection;
	DirectX::XMFLOAT3 lightDir;
	float saturation;
	DirectX::XMFLOAT4 lightColor;
	DirectX::XMFLOAT4 ambientColor;
	DirectX::XMFLOAT3 cameraPos;
	int debugView;
	DirectX::XMFLOAT4 skyColor;
	DirectX::XMFLOAT4 groundColor;
	DirectX::XMFLOAT3 fillDir;
	float envStrength;
	DirectX::XMFLOAT4 fillColor;
	DirectX::XMFLOAT4 fogColorDensity;
	DirectX::XMFLOAT4 fogSunColorFalloff;
	DirectX::XMFLOAT4 fogParams;
};
static_assert(sizeof(FrameBufferData) % 16 == 0, "cbuffer size must be a multiple of 16");
static_assert(offsetof(FrameBufferData, lightDir) == 128 && offsetof(FrameBufferData, saturation) == 140);
static_assert(offsetof(FrameBufferData, cameraPos) == 176 && offsetof(FrameBufferData, debugView) == 188);
static_assert(offsetof(FrameBufferData, fillDir) == 224 && offsetof(FrameBufferData, envStrength) == 236);
static_assert(offsetof(FrameBufferData, fogParams) == 288 && sizeof(FrameBufferData) == 304);

struct ObjectBufferData
{
	DirectX::XMFLOAT4X4 world;
	float fade = 1.0f;
	float objectPadding[3] = {};
};
static_assert(sizeof(ObjectBufferData) == 80);
static_assert(offsetof(ObjectBufferData, fade) == 64);

struct MaterialBufferData
{
	float specularIntensity;
	float roughness;
	float roughnessShiny;
	float rimStrength;
	float hasNormalMap;
	float hasSpecularMap;
	float reflectance;
	float padding0;
	DirectX::XMFLOAT4 rimColorPower;
	float rimFollowSun;
	float rimLitSideOnly;
	float metalDiffuse;
	float flipNormalGreen;
	DirectX::XMFLOAT4 skinWrap;
	DirectX::XMFLOAT4 skinParams;
};
static_assert(sizeof(MaterialBufferData) == 96);
static_assert(offsetof(MaterialBufferData, rimColorPower) == 32 && offsetof(MaterialBufferData, rimFollowSun) == 48);
static_assert(offsetof(MaterialBufferData, flipNormalGreen) == 60 && offsetof(MaterialBufferData, skinWrap) == 64);