#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "../Core/Texture.h"
#include "../Core/Material.h"
#include "Component.h"

class Mesh : public Component
{
public:
	bool LoadTexture(ID3D11Device* device, const std::wstring& filepath);
	bool LoadTextureFromMemory(ID3D11Device* deice, const unsigned char* data, int size);
	void SetMaterial();
	Material* GetMaterial() { return m_material.get(); }
	void SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context) const;
private:
	std::vector<VERTEX> m_vertices;
	std::vector<UINT> m_indices;

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer;
	std::unique_ptr<Texture> m_texture;
	std::unique_ptr<Material> m_material = nullptr;
};