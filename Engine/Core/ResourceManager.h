#pragma once
#include "Texture.h"
#include <unordered_map>
#include <string>
#include "../Types.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"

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

	AnimationData& GetAnimationData(const char* name);
private:
	static ResourceManager* m_instance;
	ID3D11Device* m_device;

	std::unordered_map<std::string, MeshData> m_model_data_dictionary;
	MeshData m_temp_model_data{};
	std::unordered_map<std::string, AnimationData> m_animation_data_dictionary;
};