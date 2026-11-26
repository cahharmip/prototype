#include "MeshRenderer.h"
#include "../Core/ResourceManager.h"
#include "../Core/GameObject.h"
#include "Skeleton.h"

bool MeshRenderer::Load(std::string filename, std::string texturedirectory)
{
	m_meshData = ResourceManager::GetInstance().LoadModel(filename, texturedirectory);
	std::wstring wstr(filename.begin(), filename.end());
	return true;
}

void MeshRenderer::LoadSurfaceMaps(ID3D11Device* device, const std::string& normalPath, const std::string& specularPath)
{
	m_normalMap = std::make_unique<Texture>();
	if (!m_normalMap->Load(device, normalPath, false)) m_normalMap.reset(); // data, not colour: no sRGB decode
	m_specularMap = std::make_unique<Texture>();
	if (!m_specularMap->Load(device, specularPath, true)) m_specularMap.reset();
	m_material->hasNormalMap = m_normalMap != nullptr;
	m_material->hasSpecularMap = m_specularMap != nullptr;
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
	// Create Vertex Buffer -> Canvas for draw vertex
	D3D11_BUFFER_DESC vbuffer_desc;
	ZeroMemory(&vbuffer_desc, sizeof(vbuffer_desc));

	vbuffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vbuffer_desc.ByteWidth = sizeof(VERTEX) * (UINT) m_meshData->vertices.size();
	vbuffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbuffer_desc.CPUAccessFlags = 0;

	D3D11_SUBRESOURCE_DATA vData = {};
	ZeroMemory(&vData, sizeof(D3D11_SUBRESOURCE_DATA));
	vData.pSysMem = m_meshData->vertices.data(); //TODO: should loop for all vertices

	HRESULT hr = device->CreateBuffer(&vbuffer_desc, &vData, m_pVBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"MeshRenderer: Create vertex Buffer failed", L"Error", MB_OK);
	}

	// Create Index Buffer -> Canvas to identify how to draw the 3D object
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

	m_material = std::make_unique<Material>();
}

void MeshRenderer::Draw(ID3D11DeviceContext* context)
{
	static Microsoft::WRL::ComPtr<ID3D11RasterizerState> s_noCullState; //TODO: Bad design need a flag or something to make it activate or not.
	if (!s_noCullState)
	{
		D3D11_RASTERIZER_DESC rd = {};
		rd.FillMode = D3D11_FILL_SOLID;
		rd.CullMode = D3D11_CULL_NONE;
		ID3D11Device* device;
		context->GetDevice(&device);
		device->CreateRasterizerState(&rd, &s_noCullState);
	}
	if (s_depthOnly && (m_useAlphaBlend || !m_castShadows)) return; // R02: see-through meshes (floor, blob) cast no shadow
	if (!s_depthOnly) context->RSSetState(s_noCullState.Get()); // the shadow pass keeps its biased state

	if (s_depthOnly) {} // depth only: no blending to set
	else if (m_useAlphaBlend)
	{
		static Microsoft::WRL::ComPtr<ID3D11BlendState> s_alphaBlendState; //TODO: Bad design same as s_noCullState, should live somewhere shared.
		if (!s_alphaBlendState)
		{
			D3D11_BLEND_DESC bd = {};
			bd.RenderTarget[0].BlendEnable = TRUE;
			bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
			bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
			bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
			bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
			bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			ID3D11Device* device;
			context->GetDevice(&device);
			device->CreateBlendState(&bd, &s_alphaBlendState);
		}
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		context->OMSetBlendState(s_alphaBlendState.Get(), blendFactor, 0xffffffff);

		// blended objects shouldn't write depth either, or an invisible/translucent
		// surface can still occlude/z-fight things drawn near it (e.g. a transparent
		// floor vs. the shadow blob sitting just above it).
		static Microsoft::WRL::ComPtr<ID3D11DepthStencilState> s_noDepthWriteState;
		if (!s_noDepthWriteState)
		{
			D3D11_DEPTH_STENCIL_DESC dsd = {};
			dsd.DepthEnable = TRUE;
			dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
			dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
			ID3D11Device* device;
			context->GetDevice(&device);
			device->CreateDepthStencilState(&dsd, &s_noDepthWriteState);
		}
		context->OMSetDepthStencilState(s_noDepthWriteState.Get(), 0);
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

		context->VSSetConstantBuffers(3, 1, m_BoneBuffer.GetAddressOf());
	}

	// bind shader pair + b2 (shininess) from material
	if (m_material) m_material->Bind(context);
	if (s_depthOnly) context->PSSetShader(nullptr, nullptr, 0); // R02: depth is all the shadow map needs
	else
	{
		// R05: t2 normal map, t3 specular map (nothing bound = the material's flags say off)
		ID3D11ShaderResourceView* none = nullptr;
		if (m_normalMap) m_normalMap->Bind(context, 2); else context->PSSetShaderResources(2, 1, &none);
		if (m_specularMap) m_specularMap->Bind(context, 3); else context->PSSetShaderResources(3, 1, &none);
	}

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, m_pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	ID3D11ShaderResourceView* nullSRV = nullptr;

	// SetGeometry meshes (floor, ...) have no submeshes: one draw, no texture
	if (m_meshData->subMeshs.empty())
	{
		context->PSSetShaderResources(0, 1, &nullSRV);
		context->DrawIndexed((UINT)m_meshData->indices.size(), 0, 0);
		return;
	}

	// One draw per submesh with ITS material's texture. (Before: every texture was bound to slot 0 in a row,
	// so the last one was used for the whole model, and an empty slot crashed.)
	// An empty slot binds nothing: SampleBaseColor then falls back to the vertex color.
	for (const SubMesh& sub : m_meshData->subMeshs)
	{
		const Texture* tex = nullptr;
		if (sub.materialindex >= 0 && sub.materialindex < (int)m_meshData->texture.size()) tex = m_meshData->texture[sub.materialindex].get();

		if (tex != nullptr) tex->Bind(context, 0);
		else context->PSSetShaderResources(0, 1, &nullSRV);

		// the merged index buffer already holds global vertex indices (CreateMeshData adds the base), so baseVertex = 0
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


