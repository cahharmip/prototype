#pragma once
#include "pch.h"

struct SubMesh {
	std::string meshname;				
	int materialindex = 0;					
	unsigned int vertexBase = 0;			
	unsigned int vertexNum  = 0;				
	unsigned int indexBase = 0;
	unsigned int indexNum = 0;
	std::string	 mtrlname;				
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

static constexpr int MAX_BONES = 300;

struct BoneConstantBufferData
{
	DirectX::XMFLOAT4X4 bones[MAX_BONES]; //TODO: 200 is max bones try to fix it later.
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

//b0 - uploaded once per frame
struct FrameBufferData
{
	DirectX::XMFLOAT4X4 view;
	DirectX::XMFLOAT4X4 projection;
	DirectX::XMFLOAT3 lightDir;
	float padding;
	DirectX::XMFLOAT4 lightColor;
	DirectX::XMFLOAT4 ambientColor;
	DirectX::XMFLOAT3 cameraPos;
	float saturation;
	DirectX::XMFLOAT4 skyColor;    // hemisphere ambient: what a surface facing up gets
	DirectX::XMFLOAT4 groundColor; // ... facing down (in between: blended by the normal's height)
	DirectX::XMFLOAT3 fillDir;     // a second, dimmer directional light (diffuse only)
	float padding2;
	DirectX::XMFLOAT4 fillColor;
	// R04 height fog (0 density = off): colour.rgb + density, sun-side colour.rgb + height falloff,
	// x start distance, y max opacity, z sun glow sharpness
	DirectX::XMFLOAT4 fogColorDensity;
	DirectX::XMFLOAT4 fogSunColorFalloff;
	DirectX::XMFLOAT4 fogParams;
};

//b1 - uploaded once per object
struct ObjectBufferData
{
	DirectX::XMFLOAT4X4 world;
};

//b2 - uploaded per material switch (owned by Material)
struct MaterialBufferData
{
	float shininess;
	float specularIntensity;
	float pad0, pad1; //cbuffer must be 16 byte aligned  (1 float is 4byte)
};