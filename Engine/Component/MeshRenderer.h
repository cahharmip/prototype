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
	// R05/R09c: normal + specular maps (side-car PNGs: the cooked .model keeps only the diffuse), shared with the
	// material set that owns them. nullptr = that map off; the shader falls back (vertex normal / flat reflectance).
	void SetSurfaceMaps(std::shared_ptr<Texture> normalMap, std::shared_ptr<Texture> specularMap)
	{
		m_normalMap = std::move(normalMap);
		m_specularMap = std::move(specularMap);
	}
	// R07 material slots (マテリアルスロット): split the mesh by a material ID map (pixel = slot * 100) into one
	// submesh per slot, voting per mesh piece (triangles sharing vertices = one UV shell) so a piece never ends up
	// half one material, half another. Call after Load and BEFORE Init (Init uploads the index order).
	bool SplitIntoSlots(const std::string& materialIdPath, int slotCount);
	// S17 (D-98): drop every triangle whose three corners all lie inside the box (model space), from the drawn mesh
	// AND from what a collision mesh built from GetMeshData() sees: one prop out of a model that was cooked as one
	// piece per material (the .model keeps no part names). Call after Load, BEFORE Init. The data is cached and
	// shared, so the box is remembered on it: the same box again (a scene restart) reports alreadyApplied and drops
	// nothing; dropped == 0 on a box's first use means the box misses the model (stale data).
	struct TrimResult { bool alreadyApplied = false; int dropped = 0; };
	TrimResult RemoveTrianglesInside(const DirectX::XMFLOAT3& boxMin, const DirectX::XMFLOAT3& boxMax);
	// R11b: 1 = solid; lower = dithered (a body too close to the camera). Set by the scene each frame.
	void SetFade(float fade) { m_fade = fade; }
	float GetFade() const { return m_fade; }
	Material& GetSlotMaterial(int slot); // 0 = the base material (GetMaterial); a slot the set lacks = the base too
	// R09b: use these (shared) materials, slot i = materials[i] (a material file's MaterialSet)
	void SetSlotMaterials(const std::vector<std::shared_ptr<Material>>& materials);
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

	std::shared_ptr<Material> m_material;  // R09b: shared with other meshes using the same material file
	std::unique_ptr<MeshData> m_ownedMeshData;
	MeshData* m_meshData = nullptr;
	bool m_useAlphaBlend = false;
	bool m_castShadows = true; // R02: drawn into the shadow map
	std::shared_ptr<Texture> m_normalMap, m_specularMap; // R05 (owned by the material set)
	float m_fade = 1.0f; // R11b
	std::vector<std::shared_ptr<Material>> m_slotMaterials; // R07: [0] unused (= m_material)
	// render states (R09b: members made in Init, not function statics; D3D hands out the same object for an
	// identical description, so many meshes don't mean many states)
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_noCullState;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_alphaBlendState;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_noDepthWriteState;
};