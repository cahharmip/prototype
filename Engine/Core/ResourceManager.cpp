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

	// A converted static model (asset_pipeline_playground: convert_arena.bat): no importer, the file is read straight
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

const AnimationData* ResourceManager::FindAnimationData(const std::string& name) const
{
	auto it = m_animation_data_dictionary.find(name);
	return it == m_animation_data_dictionary.end() ? nullptr : &it->second;
}

const ResourceManager::VertexShaderEntry* ResourceManager::GetVertexShader(const std::wstring& path)
{
	if (auto it = m_vertexShaders.find(path); it != m_vertexShaders.end()) return it->second.shader ? &it->second : nullptr;
	Microsoft::WRL::ComPtr<ID3DBlob> blob, err;
	if (FAILED(D3DCompileFromFile(path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "vs_5_0", 0, 0, &blob, &err)))
	{
		if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
		MessageBox(nullptr, path.c_str(), L"Shader cache: vertex shader compile failed", MB_OK);
		m_vertexShaders[path] = {}; // remembered as failed: no second message box, no recompile
		return nullptr;
	}
	VertexShaderEntry entry;
	// the layout of VERTEX (Types.h), the one vertex format of every mesh
	const D3D11_INPUT_ELEMENT_DESC ied[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"BONEINDICES", 0, DXGI_FORMAT_R32G32B32A32_SINT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"BONEWEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};
	if (FAILED(m_device->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &entry.shader)) ||
		FAILED(m_device->CreateInputLayout(ied, ARRAYSIZE(ied), blob->GetBufferPointer(), blob->GetBufferSize(), &entry.layout)))
	{
		MessageBox(nullptr, path.c_str(), L"Shader cache: vertex shader / input layout failed", MB_OK);
		return nullptr;
	}
	return &(m_vertexShaders[path] = std::move(entry));
}

ID3D11PixelShader* ResourceManager::GetPixelShader(const std::wstring& path)
{
	if (auto it = m_pixelShaders.find(path); it != m_pixelShaders.end()) return it->second.Get();
	Microsoft::WRL::ComPtr<ID3DBlob> blob, err;
	if (FAILED(D3DCompileFromFile(path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &blob, &err)))
	{
		if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
		MessageBox(nullptr, path.c_str(), L"Shader cache: pixel shader compile failed", MB_OK);
		m_pixelShaders[path] = nullptr; // remembered as failed
		return nullptr;
	}
	Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
	if (FAILED(m_device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &ps))) return nullptr;
	return (m_pixelShaders[path] = ps).Get();
}

MaterialSet& ResourceManager::GetMaterialSet(const std::string& path)
{
	auto it = m_materialSets.find(path);
	if (it != m_materialSets.end()) return it->second;
	MaterialSet& set = m_materialSets[path];
	set.loaded = ReadMaterialFile(path, set.file);
	return set;
}
