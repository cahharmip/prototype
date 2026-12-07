#include "MeshRenderer.h"
#include "../Core/ResourceManager.h"
#include "../Core/GameObject.h"
#include "Skeleton.h"
#include "../Shader/ShaderSlots.hlsli"
#include "../Library/stb_image.h"
#include <numeric>
#include <algorithm>

bool MeshRenderer::Load(std::string filename, std::string texturedirectory)
{
	m_meshData = ResourceManager::GetInstance().LoadModel(filename, texturedirectory);
	std::wstring wstr(filename.begin(), filename.end());
	return true;
}

Material& MeshRenderer::GetSlotMaterial(int slot)
{
	if (slot <= 0 || slot >= (int)m_slotMaterials.size() || !m_slotMaterials[slot]) return *m_material;
	return *m_slotMaterials[slot];
}

void MeshRenderer::SetSlotMaterials(const std::vector<std::shared_ptr<Material>>& materials)
{
	if (materials.empty()) return;
	m_material = materials[0];
	m_slotMaterials.assign(materials.size(), nullptr);
	for (size_t i = 1; i < materials.size(); ++i) m_slotMaterials[i] = materials[i];
}

bool MeshRenderer::SplitIntoSlots(const std::string& materialIdPath, int slotCount)
{
	if (m_meshData == nullptr || m_meshData->subMeshs.empty()) return false;
	if (m_meshData->slotsSplit) return true;
	int w = 0, h = 0, ch = 0;
	unsigned char* ids = stbi_load(materialIdPath.c_str(), &w, &h, &ch, 1);
	if (!ids) return false;

	const std::vector<VERTEX>& verts = m_meshData->vertices;
	const std::vector<unsigned int>& idx = m_meshData->indices;
	auto slotAt = [&](float u, float v)
	{
		u -= std::floor(u); v -= std::floor(v);
		int x = (std::min)(w - 1, (int)(u * w)), y = (std::min)(h - 1, (int)(v * h));
		return std::clamp((ids[y * w + x] + 50) / 100, 0, slotCount - 1);
	};

	std::vector<unsigned int> parent(verts.size());
	std::iota(parent.begin(), parent.end(), 0u);
	auto find = [&](unsigned int a) { while (parent[a] != a) { parent[a] = parent[parent[a]]; a = parent[a]; } return a; };
	{
		std::unordered_map<uint64_t, unsigned int> firstAtUv;
		for (unsigned int i = 0; i < (unsigned int)verts.size(); ++i)
		{
			auto q = [](float f) { return (uint64_t)(uint32_t)(int32_t)std::lround(f * 4096.0f); };
			const VERTEX& vx = verts[i];
			uint64_t key = q(vx.uv.x) * 0x9E3779B97F4A7C15ull ^ q(vx.uv.y) * 0xC2B2AE3D27D4EB4Full
				^ q(vx.position.x) * 0x165667B19E3779F9ull ^ q(vx.position.y) * 0x27D4EB2F165667C5ull ^ q(vx.position.z) * 0x85EBCA77C2B2AE63ull;
			auto [it, fresh] = firstAtUv.try_emplace(key, i);
			if (!fresh) parent[find(i)] = find(it->second);
		}
	}
	for (size_t t = 0; t + 2 < idx.size(); t += 3)
	{
		unsigned int a = find(idx[t]), b = find(idx[t + 1]), c = find(idx[t + 2]);
		parent[b] = a; parent[find(c)] = a;
	}
	std::unordered_map<unsigned int, std::vector<float>> votes;
	for (size_t t = 0; t + 2 < idx.size(); t += 3)
	{
		const VERTEX& A = verts[idx[t]]; const VERTEX& B = verts[idx[t + 1]]; const VERTEX& C = verts[idx[t + 2]];
		float u = (A.uv.x + B.uv.x + C.uv.x) / 3.0f, v = (A.uv.y + B.uv.y + C.uv.y) / 3.0f;
		float area = std::fabs((B.uv.x - A.uv.x) * (C.uv.y - A.uv.y) - (C.uv.x - A.uv.x) * (B.uv.y - A.uv.y)) + 1e-9f;
		std::vector<float>& v4 = votes[find(idx[t])];
		if (v4.empty()) v4.assign(slotCount, 0.0f);
		v4[slotAt(u, v)] += area;
	}
	stbi_image_free(ids);
	std::unordered_map<unsigned int, int> pieceSlot;
	for (auto& [piece, v] : votes) pieceSlot[piece] = (int)(std::max_element(v.begin(), v.end()) - v.begin());

	std::vector<unsigned int> newIdx;
	std::vector<SubMesh> newSubs;
	std::vector<int> trisPerSlot(slotCount, 0);
	for (const SubMesh& sub : m_meshData->subMeshs)
	{
		for (int s = 0; s < slotCount; ++s)
		{
			SubMesh part = sub;
			part.slot = s;
			part.indexBase = (unsigned int)newIdx.size();
			for (unsigned int t = sub.indexBase; t + 2 < sub.indexBase + sub.indexNum; t += 3)
			{
				if (pieceSlot[find(idx[t])] != s) continue;
				newIdx.insert(newIdx.end(), { idx[t], idx[t + 1], idx[t + 2] });
				++trisPerSlot[s];
			}
			part.indexNum = (unsigned int)newIdx.size() - part.indexBase;
			if (part.indexNum > 0) newSubs.push_back(part);
		}
	}
	m_meshData->indices = std::move(newIdx);
	m_meshData->subMeshs = std::move(newSubs);
	m_meshData->slotsSplit = true;
	std::wstring log = L"SplitIntoSlots: " + std::wstring(materialIdPath.begin(), materialIdPath.end()) + L" pieces "
		+ std::to_wstring(pieceSlot.size()) + L", triangles per slot:";
	for (int n : trisPerSlot) log += L" " + std::to_wstring(n);
	Debug::Log(log + L"\n");
	return true;
}

MeshRenderer::TrimResult MeshRenderer::RemoveTrianglesInside(const DirectX::XMFLOAT3& boxMin, const DirectX::XMFLOAT3& boxMax)
{
	if (m_meshData == nullptr) return {};
	auto same = [](const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
	for (const auto& [lo, hi] : m_meshData->removedBoxes)
		if (same(lo, boxMin) && same(hi, boxMax)) return { true, 0 };
	m_meshData->removedBoxes.emplace_back(boxMin, boxMax);
	auto inside = [&](unsigned int i)
	{
		const DirectX::XMFLOAT3& p = m_meshData->vertices[i].position;
		return p.x >= boxMin.x && p.x <= boxMax.x && p.y >= boxMin.y && p.y <= boxMax.y && p.z >= boxMin.z && p.z <= boxMax.z;
	};
	const std::vector<unsigned int>& idx = m_meshData->indices;
	std::vector<unsigned int> newIdx;
	newIdx.reserve(idx.size());
	std::vector<SubMesh> newSubs;
	int dropped = 0;
	for (const SubMesh& sub : m_meshData->subMeshs)
	{
		SubMesh part = sub;
		part.indexBase = (unsigned int)newIdx.size();
		for (unsigned int t = sub.indexBase; t + 2 < sub.indexBase + sub.indexNum; t += 3)
		{
			if (inside(idx[t]) && inside(idx[t + 1]) && inside(idx[t + 2])) { ++dropped; continue; }
			newIdx.insert(newIdx.end(), { idx[t], idx[t + 1], idx[t + 2] });
		}
		part.indexNum = (unsigned int)newIdx.size() - part.indexBase;
		if (part.indexNum > 0) newSubs.push_back(part);
	}
	if (dropped == 0) return {};
	m_meshData->indices = std::move(newIdx);
	m_meshData->subMeshs = std::move(newSubs);
	return { false, dropped };
}

void MeshRenderer::SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
	m_ownedMeshData = std::make_unique<MeshData>();
	m_ownedMeshData->vertices.assign(vertices, vertices + vertexCount);
	m_ownedMeshData->indices.assign(indices, indices + indexCount);
	m_meshData = m_ownedMeshData.get();
}

void MeshRenderer::Init(ID3D11Device* device)
{
	D3D11_BUFFER_DESC vbuffer_desc;
	ZeroMemory(&vbuffer_desc, sizeof(vbuffer_desc));

	vbuffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vbuffer_desc.ByteWidth = sizeof(VERTEX) * (UINT) m_meshData->vertices.size();
	vbuffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbuffer_desc.CPUAccessFlags = 0;

	D3D11_SUBRESOURCE_DATA vData = {};
	ZeroMemory(&vData, sizeof(D3D11_SUBRESOURCE_DATA));
	vData.pSysMem = m_meshData->vertices.data();

	HRESULT hr = device->CreateBuffer(&vbuffer_desc, &vData, m_pVBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"MeshRenderer: Create vertex Buffer failed", L"Error", MB_OK);
	}

	CD3D11_BUFFER_DESC iDesc = {};
	ZeroMemory(&iDesc, sizeof(CD3D11_BUFFER_DESC));
	iDesc.Usage = D3D11_USAGE_DEFAULT;
	iDesc.ByteWidth = sizeof(UINT) * (UINT)m_meshData->indices.size();
	iDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA iData;
	ZeroMemory(&iData, sizeof(D3D11_SUBRESOURCE_DATA));
	iData.pSysMem = m_meshData->indices.data();
	iData.SysMemPitch = 0;
	iData.SysMemSlicePitch = 0;

	hr = device->CreateBuffer(
		&iDesc,
		&iData,
		m_pIBuffer.GetAddressOf()
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"MeshRenderer: Create index Buffer failed", L"Error", MB_OK);
	}

	CreateBoneBuffer(device);

	if (!m_material) m_material = std::make_shared<Material>();
	D3D11_RASTERIZER_DESC rd = {};
	rd.FillMode = D3D11_FILL_SOLID;
	rd.CullMode = D3D11_CULL_NONE;
	device->CreateRasterizerState(&rd, &m_noCullState);
	D3D11_BLEND_DESC bd = {};
	bd.RenderTarget[0].BlendEnable = TRUE;
	bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	device->CreateBlendState(&bd, &m_alphaBlendState);
	D3D11_DEPTH_STENCIL_DESC dsd = {};
	dsd.DepthEnable = TRUE;
	dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	device->CreateDepthStencilState(&dsd, &m_noDepthWriteState);
}

void MeshRenderer::Draw(ID3D11DeviceContext* context, RenderPass pass)
{
	const bool depthOnly = pass == RenderPass::ShadowDepth;
	if (depthOnly && (m_useAlphaBlend || !m_castShadows)) return;
	if (!depthOnly) context->RSSetState(m_noCullState.Get());

	if (depthOnly) {}
	else if (m_useAlphaBlend)
	{
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		context->OMSetBlendState(m_alphaBlendState.Get(), blendFactor, 0xffffffff);

		context->OMSetDepthStencilState(m_noDepthWriteState.Get(), 0);
	}
	else
	{
		context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
		context->OMSetDepthStencilState(nullptr, 0);
	}

	if (Skeleton* skeleton = owner->GetComponent<Skeleton>())
	{
		const auto& animBone = skeleton->GetBoneConstantBufferData();

		D3D11_MAPPED_SUBRESOURCE msr;

		HRESULT hr = context->Map(
			m_BoneBuffer.Get(),
			0,
			D3D11_MAP_WRITE_DISCARD, 0, &msr);

		if (SUCCEEDED(hr))
		{
			auto* dst = reinterpret_cast<DirectX::XMFLOAT4X4*>(msr.pData);
			for (int i = 0; i < MAX_BONES; ++i)
				XMStoreFloat4x4(&dst[i], XMMatrixTranspose(XMLoadFloat4x4(&animBone.bones[i])));
			context->Unmap(m_BoneBuffer.Get(), 0); 
		}

		context->VSSetConstantBuffers(SLOT_CB_BONES, 1, m_BoneBuffer.GetAddressOf());
	}

	if (m_material) m_material->Bind(context);
	if (depthOnly) context->PSSetShader(nullptr, nullptr, 0);
	else
	{
		ID3D11ShaderResourceView* none = nullptr;
		if (m_normalMap) m_normalMap->Bind(context, SLOT_TEX_NORMAL); else context->PSSetShaderResources(SLOT_TEX_NORMAL, 1, &none);
		if (m_specularMap) m_specularMap->Bind(context, SLOT_TEX_SPECULAR); else context->PSSetShaderResources(SLOT_TEX_SPECULAR, 1, &none);
	}

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, m_pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	ID3D11ShaderResourceView* nullSRV = nullptr;

	if (m_meshData->subMeshs.empty())
	{
		context->PSSetShaderResources(SLOT_TEX_BASE, 1, &nullSRV);
		context->DrawIndexed((UINT)m_meshData->indices.size(), 0, 0);
		return;
	}

	const Material* bound = m_material.get();
	for (const SubMesh& sub : m_meshData->subMeshs)
	{
		const Material* mat = (sub.slot > 0 && sub.slot < (int)m_slotMaterials.size() && m_slotMaterials[sub.slot])
			? m_slotMaterials[sub.slot].get() : m_material.get();
		if (!depthOnly && mat != bound && mat != nullptr) { mat->Bind(context); bound = mat; }
		const Texture* tex = nullptr;
		if (sub.materialindex >= 0 && sub.materialindex < (int)m_meshData->texture.size()) tex = m_meshData->texture[sub.materialindex].get();

		if (tex != nullptr) tex->Bind(context, SLOT_TEX_BASE);
		else context->PSSetShaderResources(SLOT_TEX_BASE, 1, &nullSRV);

		context->DrawIndexed(sub.indexNum, sub.indexBase, 0);
	}
}

bool MeshRenderer::CreateBoneBuffer(ID3D11Device* device)
{
	D3D11_BUFFER_DESC bd;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(BoneConstantBufferData);
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	HRESULT hr = device->CreateBuffer(&bd, nullptr, &m_BoneBuffer);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Animator: CreateBuffer error", L"Error", MB_OK);
		return false;
	}

	return true;
}
