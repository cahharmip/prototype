#pragma once
#include "../pch.h"
#include "../Types.h"
#include "../Core/Texture.h"
#include "../Core/Material.h"
#include "MeshData.h"
#include "Component.h"

// which pass a mesh is drawn in (R09: an argument instead of a global flag)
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
	// R05: normal + specular maps from files next to the model's textures (the cooked .model keeps only the
	// diffuse). A missing file = that map off; the shader falls back (vertex normal / flat reflectance).
	void LoadSurfaceMaps(ID3D11Device* device, const std::string& normalPath, const std::string& specularPath);
	// R07 material slots (マテリアルスロット): split the mesh by a material ID map (pixel = slot * 100) into one
	// submesh per slot, voting per mesh piece (triangles sharing vertices = one UV shell) so a piece never ends up
	// half one material, half another. Call after Load and BEFORE Init (Init uploads the index order).
	bool SplitIntoSlots(const std::string& materialIdPath, int slotCount);
	Material& GetSlotMaterial(int slot); // 0 = the base material (GetMaterial); others made on first use
	int GetSlotCount() const { return (std::max)(1, (int)m_slotMaterials.size()); }
	void Init(ID3D11Device* device);
	// R02/R09: ShadowDepth writes depth only (no pixel shader, the shadow map's own rasterizer state) and skips
	// see-through (alpha-blended) meshes and meshes that don't cast. The Renderer picks the pass.
	void Draw(ID3D11DeviceContext* context, RenderPass pass = RenderPass::Main);
private:
	bool CreateBoneBuffer(ID3D11Device* device);

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_BoneBuffer{};

	std::unique_ptr<Material> m_material;
	std::unique_ptr<MeshData> m_ownedMeshData;
	MeshData* m_meshData = nullptr;
	bool m_useAlphaBlend = false;
	bool m_castShadows = true; // R02: drawn into the shadow map
	std::unique_ptr<Texture> m_normalMap, m_specularMap; // R05
	std::vector<std::unique_ptr<Material>> m_slotMaterials; // R07: [0] unused (= m_material)
};