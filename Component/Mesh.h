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
	void SetMaterial();
	Material* GetMaterial() { return m_material; }
	void SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context) const;
	~Mesh() { delete m_material; }
private:
	std::vector<VERTEX> m_vertices;
	std::vector<UINT> m_indices;

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer;
	std::unique_ptr<Texture> m_texture;
	Material* m_material = nullptr;
};