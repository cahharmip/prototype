#pragma once
#include "../pch.h"
#include <vector>
#include <memory>

class MeshRenderer;
class Material;
class Texture;

struct MaterialFile
{
	std::string path;
	std::string normalMap, specularMap, materialIdMap;
	std::vector<std::string> slotJson;
	int SlotCount() const { return (int)slotJson.size(); }
};

struct MaterialSet
{
	MaterialFile file;
	std::vector<std::shared_ptr<Material>> slots;
	std::shared_ptr<Texture> normalMap, specularMap;
	std::wstring vertexShader;
	bool built = false, buildOk = false;
	bool loaded = false;
};

bool ReadMaterialFile(const std::string& path, MaterialFile& out);
bool ApplyMaterialSet(ID3D11Device* device, MeshRenderer& mesh, MaterialSet& set, LPCWSTR vertexShader);
bool SaveMaterialSet(MaterialSet& set);
