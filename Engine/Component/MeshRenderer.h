#pragma once
#include "../pch.h"
#include "../Types.h"
#include "../Core/Texture.h"
#include "../Core/Material.h"
#include "MeshData.h"
#include "Component.h"

enum class RenderPass { Main, ShadowDepth };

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
	void SetCastShadows(bool cast) { m_castShadows = cast; }
	void SetSurfaceMaps(std::shared_ptr<Texture> normalMap, std::shared_ptr<Texture> specularMap)
	{
		m_normalMap = std::move(normalMap);
		m_specularMap = std::move(specularMap);
	}
	bool SplitIntoSlots(const std::string& materialIdPath, int slotCount);
	struct TrimResult { bool alreadyApplied = false; int dropped = 0; };
	TrimResult RemoveTrianglesInside(const DirectX::XMFLOAT3& boxMin, const DirectX::XMFLOAT3& boxMax);
	void SetFade(float fade) { m_fade = fade; }
	float GetFade() const { return m_fade; }
	Material& GetSlotMaterial(int slot);
	void SetSlotMaterials(const std::vector<std::shared_ptr<Material>>& materials);
	int GetSlotCount() const { return (std::max)(1, (int)m_slotMaterials.size()); }
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context, RenderPass pass = RenderPass::Main);
private:
	bool CreateBoneBuffer(ID3D11Device* device);

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_BoneBuffer{};

	std::shared_ptr<Material> m_material;
	std::unique_ptr<MeshData> m_ownedMeshData;
	MeshData* m_meshData = nullptr;
	bool m_useAlphaBlend = false;
	bool m_castShadows = true;
	std::shared_ptr<Texture> m_normalMap, m_specularMap;
	float m_fade = 1.0f;
	std::vector<std::shared_ptr<Material>> m_slotMaterials;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_noCullState;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_alphaBlendState;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_noDepthWriteState;
};