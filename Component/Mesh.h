#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "../Core/Texture.h"
#include "../Core/Material.h"
#include "Component.h"

class Mesh : public Component
{
public:
	Material& GetMaterial() {
		return *m_material;
	}

	bool Load(std::string filename, std::string texturedirectory);
	void SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context) const;
private:
	std::vector<VERTEX> m_vertices;
	std::vector<UINT> m_indices;

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer;
	std::vector<std::unique_ptr<Texture>> m_texture;
	std::vector<AssimpMaterial> m_assimp_materials;
	std::unique_ptr<Material> m_material;
	std::vector<SubMesh> m_subMeshs;
	std::vector<std::string> m_diffusetexturenames;
};