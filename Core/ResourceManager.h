#pragma once
#include "Texture.h"
#include <unordered_map>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <string>
#include "../../Types.h"
#pragma comment(lib, "assimp-vc143-mtd.lib")

template <typename T>
class CTreeNode
{
public:
	T m_nodedata;
	CTreeNode<T>* m_parent{};
	std::vector<std::unique_ptr<CTreeNode<T>>> m_children;

	void Addchild(std::unique_ptr<CTreeNode<T>> child) {

		m_children.push_back(std::move(child));
	}
};

class ResourceManager
{
public:
	ResourceManager() = delete;
	ResourceManager(ID3D11Device* device) : m_device(device) {}
	~ResourceManager() = default;

	static void Init(ID3D11Device* device);
	static ResourceManager& GetInstance();

	bool LoadModel(std::string filename, std::string textureDirectory);

	std::vector<SubMesh> GetSubsets();

	std::vector<std::vector<AssimpVERTEX>> GetVertices();

	std::vector<std::vector<unsigned int>> GetIndices();

	std::vector<AssimpMaterial> GetMaterials();

	std::vector<std::unique_ptr<Texture>> GetDiffuseTextures();

	std::unordered_map<std::string, AssimpBONE> GetBoneDictionary();

	CTreeNode<std::string> GetBoneNameTree();

private:
	static ResourceManager* m_instance;
	ID3D11Device* m_device;

	std::vector<std::vector<AssimpVERTEX>> g_vertices{};

	std::vector<std::vector<unsigned int>> g_indices{};

	std::vector<SubMesh> g_subMeshs{};

	std::vector<AssimpMaterial> g_materials{};

	std::vector<std::unique_ptr<Texture>> g_diffuseTextures{};

	std::unordered_map<std::string, AssimpBONE> g_BoneDictionary{};

	std::vector<std::vector<AssimpBONE>> g_BonesPerMeshes{};

	CTreeNode<std::string>	g_AssimpNodeNameTree;				// assimpノード名ツリー

	bool GetMaterialData(const aiScene* pScene, std::string texturedirectory);

	bool GetBone(const aiScene* pScene);

	bool CreateEmptyBoneDictionary(aiNode* node);
	std::vector<AssimpBONE> GetBonesPerMesh(const aiMesh* mesh);
	void SetBoneDataToVertices();
	void CreateNodeTree(aiNode* node, CTreeNode<std::string>* ptree);
};