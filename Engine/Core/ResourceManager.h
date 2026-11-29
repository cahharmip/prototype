#pragma once
#include "Texture.h"
#include <unordered_map>
#include <string>
#include "../Types.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"
#include "MaterialFile.h"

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
	// nullptr when no clip was loaded under this name: data files name clips, so a typo is refused, not an assert
	const AnimationData* FindAnimationData(const std::string& name) const;

	// R09 shader cache (シェーダーキャッシュ): a shader file is compiled once; every Material using it shares the
	// objects. Vertex shaders come with the VERTEX input layout. nullptr = compile failed (a message box says which).
	struct VertexShaderEntry
	{
		Microsoft::WRL::ComPtr<ID3D11VertexShader> shader;
		Microsoft::WRL::ComPtr<ID3D11InputLayout> layout;
	};
	const VertexShaderEntry* GetVertexShader(const std::wstring& path);
	ID3D11PixelShader* GetPixelShader(const std::wstring& path);

	// R09b material registry: one MaterialSet per material file, read once and shared by every mesh using it
	// (a missing / broken file = one default slot, logged once)
	MaterialSet& GetMaterialSet(const std::string& path);
private:
	static ResourceManager* m_instance;
	ID3D11Device* m_device;

	std::unordered_map<std::string, MeshData> m_model_data_dictionary;
	MeshData m_temp_model_data{};
	std::unordered_map<std::string, AnimationData> m_animation_data_dictionary;
	std::unordered_map<std::wstring, VertexShaderEntry> m_vertexShaders;
	std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<ID3D11PixelShader>> m_pixelShaders;
	std::unordered_map<std::string, MaterialSet> m_materialSets;
};