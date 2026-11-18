#include "ResourceManager.h"
#include "AssetCache.h"

ResourceManager* ResourceManager::m_instance = nullptr;

namespace Helper
{
	void DumpBoneTree(BoneNode* node, int depth = 0)
	{
		std::string indent(depth * 2, ' ');
		Debug::Log(Debug::ToWideString(indent.c_str()) + Debug::ToWideString(node->nodeName.c_str()) + L" (parent: " + (node->m_parent ? Debug::ToWideString(node->m_parent->nodeName.c_str()) : L"none") + L")\n");

		for (auto& child : node->m_children)
			DumpBoneTree(child.get(), depth + 1);
	}
};

void ResourceManager::Init(ID3D11Device* device)
{
	if (m_instance == nullptr)	m_instance = new ResourceManager(device);
}

ResourceManager& ResourceManager::GetInstance()
{
	return *m_instance;
}

MeshData* ResourceManager::LoadModel(std::string filepath, std::string textureDirectory, bool doCache)
{
	auto mesh = m_model_data_dictionary.find(filepath);
	if ( mesh != m_model_data_dictionary.end())
	{
		return &mesh->second;
	}

	// A converted static model (asset_pipeline_playground: convert_arena.bat): no Assimp, the file is read straight
	// into MeshData; only the textures are made here. (Always kept in the dictionary.)
	const std::string modelExt = ".model";
	if (filepath.size() > modelExt.size() && filepath.compare(filepath.size() - modelExt.size(), modelExt.size(), modelExt) == 0)
	{
		MeshData converted{};
		std::vector<std::vector<unsigned char>> textureBytes;
		if (!AssetCache::ReadModelFile(filepath, converted, textureBytes))
		{
			std::wstring wstr(filepath.begin(), filepath.end());
			MessageBox(nullptr, wstr.c_str(), L"ResourceManager: .model file missing or broken", MB_OK);
			return nullptr;
		}

		converted.texture.resize(textureBytes.size()); // one slot per material, empty = nullptr (Draw binds nothing)
		for (size_t m = 0; m < textureBytes.size(); ++m)
		{
			if (textureBytes[m].empty()) continue;
			std::unique_ptr<Texture> texture = std::make_unique<Texture>();
			if (texture->LoadFromMemory(m_device, textureBytes[m].data(), (int)textureBytes[m].size())) converted.texture[m] = std::move(texture);
		}

		m_model_data_dictionary[filepath] = std::move(converted);
		return &m_model_data_dictionary[filepath];
	}
	return nullptr;
}

bool ResourceManager::LoadAnimation(std::string filepath, std::string setName, std::string bindMeshFilepath)
{
	if (m_animation_data_dictionary.find(setName) != m_animation_data_dictionary.end())
	{
		return true;
	}

	const MeshData* bindMesh = nullptr;
	auto bindIt = m_model_data_dictionary.find(bindMeshFilepath);
	if (bindIt != m_model_data_dictionary.end()) bindMesh = &bindIt->second;

	// An authored clip from the animation editor (.anim): no FBX at all
	const std::string animExt = ".anim";
	if (filepath.size() > animExt.size() && filepath.compare(filepath.size() - animExt.size(), animExt.size(), animExt) == 0)
	{
		AnimationData authored;
		if (!AssetCache::ReadAnimationFile(filepath, authored, bindMesh))
		{
			std::wstring wstr(filepath.begin(), filepath.end());
			MessageBox(nullptr, wstr.c_str(), L"ResourceManager: .anim file missing or broken", MB_OK);
			return false;
		}
		authored.animationName = setName;
		m_animation_data_dictionary[setName] = std::move(authored);
		return true;
	}
	return false;
}

AnimationData& ResourceManager::GetAnimationData(const char* name)
{
	auto it = m_animation_data_dictionary.find(name);
	assert(it != m_animation_data_dictionary.end());
	return it->second;
}