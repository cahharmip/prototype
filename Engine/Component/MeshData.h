#pragma once
#include "../pch.h"
#include "../Types.h"
#include "../Core/Material.h"
#include "../Core/Texture.h"

struct MeshData
{
public:
	std::vector<VERTEX> vertices;
	std::vector<unsigned int> indices;
	std::vector<std::unique_ptr<Texture>> texture;
	std::vector<Material> materials;
	std::vector<SubMesh> subMeshs;
	std::vector<std::string> diffusetexturenames;
	std::unordered_map<std::string, Bone> boneDictionary{};
	BoneNode boneTree;
	bool slotsSplit = false; // R07: SplitIntoSlots already ran (the data is cached and shared)
	// S17: boxes RemoveTrianglesInside already cut out of this (cached, shared) data: a scene restart finds its box
	// here instead of dropping 0 triangles and looking like a box that no longer meets the model
	std::vector<std::pair<DirectX::XMFLOAT3, DirectX::XMFLOAT3>> removedBoxes;
};