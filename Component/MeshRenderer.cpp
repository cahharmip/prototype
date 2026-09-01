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

void MeshRenderer::SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
	//m_vertices.assign(vertices, vertices + vertexCount);
	//m_indices.assign(indices, indices + indexCount);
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
	context->RSSetState(s_noCullState.Get());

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
			context->Unmap(m_BoneBuffer.Get(), 0);   // © once, after the loop
		}

		context->VSSetConstantBuffers(3, 1, m_BoneBuffer.GetAddressOf());
	}

	// bind shader pair + b2 (shininess) from material
	if (m_material) m_material->Bind(context);
	
	if (m_meshData->texture.size() > 0)
	{
		for (auto& tex : m_meshData->texture)
		{
			tex->Bind(context, 0);
		}
	}
	else
	{
		ID3D11ShaderResourceView* nullSRV = nullptr;
		context->PSSetShaderResources(0, 1, &nullSRV);
	}

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, m_pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->DrawIndexed((UINT)m_meshData->indices.size(), 0, 0);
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


