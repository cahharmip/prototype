#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "../Core/Texture.h"
#include "../Core/Material.h"
#include "MeshData.h"
#include "Component.h"

class MeshRenderer : public Component
{
public:
	Material& GetMaterial() {
		return *m_material;
	}

	bool Load(std::string filename, std::string texturedirectory);
	void SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	const MeshData* GetMeshData() const { return m_meshData; }
	void SetAlphaBlend(bool enable) { m_useAlphaBlend = enable; }
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context);
private:
	bool CreateBoneBuffer(ID3D11Device* device);

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_BoneBuffer{};

	std::unique_ptr<Material> m_material;
	std::unique_ptr<MeshData> m_ownedMeshData;
	MeshData* m_meshData = nullptr;
	bool m_useAlphaBlend = false;
};