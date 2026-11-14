#pragma once
#include "pch.h"
#include	<assimp\scene.h>
#include	<assimp\postprocess.h>
#include	<assimp\cimport.h>

//---- Assimp -------
struct AssimpVERTEX
{
	std::string meshname;		
	aiVector3D	pos;
	aiVector3D	normal;
	aiColor4D	color;
	aiVector3D	uv;
	int			materialindex;	
	std::string mtrlname;		

	int			boneIndex[4];	
	float		boneWeight[4];	
	std::string	boneName[4];	
	int			boneCount = 0;	
};

struct SubMesh {
	std::string meshname;				
	int materialindex = 0;					
	unsigned int vertexBase = 0;			
	unsigned int vertexNum  = 0;				
	unsigned int indexBase = 0;
	unsigned int indexNum = 0;
	std::string	 mtrlname;				
};

struct AssimpMaterial {
	std::string mtrlname;				
	aiColor4D	ambient;				
	aiColor4D	diffuse;				
	aiColor4D	specular;				
	aiColor4D	emission;				
	float		shininess;				
	std::string diffusetexturename;		
	bool textureEnable = false;
};

struct WEIGHT {
	std::string bonename;				
	std::string meshname;				
	float weight = 0.0f;						
	int	vertexindex = 0;					
};

struct AssimpBONE
{
	int			idx = 0;					
	std::string bonename;				
	std::string meshname;				
	std::string armaturename;			
	aiMatrix4x4 matrix{};				
	aiMatrix4x4 animationMatrix{};		
	aiMatrix4x4 offsetMatrix{};			
	std::vector<WEIGHT> weights;		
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