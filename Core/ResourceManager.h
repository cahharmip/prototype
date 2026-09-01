#pragma once
#include "Texture.h"
#include <unordered_map>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <string>
#include "../../Types.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"
#pragma comment(lib, "assimp-vc143-mtd.lib")

class ResourceManager
{
public:
	ResourceManager() = delete;
	ResourceManager(ID3D11Device* device) : m_device(device) {}
	~ResourceManager() = default;

	static void Init(ID3D11Device* device);
	static ResourceManager& GetInstance();

	MeshData* LoadModel(std::string filepath, std::string textureDirectory = "", bool doCache = true);

	bool LoadAnimation(std::string filepath, std::string setName, std::string bindMeshFilepath);

	static DirectX::XMFLOAT4X4 aiToXMFloat4x4(const aiMatrix4x4& from) 
	{
		return DirectX::XMFLOAT4X4(
			from.a1, from.b1, from.c1, from.d1,
			from.a2, from.b2, from.c2, from.d2,
			from.a3, from.b3, from.c3, from.d3,
			from.a4, from.b4, from.c4, from.d4
		);
	}

	AnimationData& GetAnimationData(const char* name, int idx);
private:
	static ResourceManager* m_instance;
	ID3D11Device* m_device;

	std::unordered_map<std::string, MeshData> m_model_data_dictionary;
	MeshData m_temp_model_data{};
	std::unordered_map<std::string, AnimationData> m_animation_data_dictionary;

	void CreateMeshData(MeshData& meshData, 
		std::vector<std::vector<AssimpVERTEX>> aiVertices,
		std::vector<std::vector<unsigned int>> aiIndices,
		std::vector<AssimpMaterial> aiMaterials,
		std::unordered_map<std::string, AssimpBONE> aiBoneDictionary,
		std::vector<std::vector<AssimpBONE>> aiBonesPerMeshes);

	bool GetMaterialData(const aiScene* scene, std::string texturedirectory, std::vector<std::unique_ptr<Texture>>& diffuseTextures, std::vector<AssimpMaterial>& aiMaterials);
	bool GetBone(const aiScene* pScene, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary, std::vector<std::vector<AssimpBONE>>& aiBonesPerMeshes, std::vector<std::vector<AssimpVERTEX>>& aiVertices, BoneNode& boneNodeTree);
	bool CreateEmptyBoneDictionary(aiNode* node, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary);
	std::vector<AssimpBONE> GetBonesPerMesh(const aiMesh* mesh, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary);
	void SetBoneDataToVertices(std::vector<std::vector<AssimpVERTEX>>& aiVertices, std::unordered_map<std::string, AssimpBONE>& aiBoneDictionary, std::vector<std::vector<AssimpBONE>>& aiBonesPerMeshes);
	void CreateNodeTree(aiNode* node, BoneNode* ptree);

	Assimp::Importer m_animationImporter;
};