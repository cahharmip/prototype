#include "Mesh.h"

bool Mesh::LoadTexture(ID3D11Device* device, const std::wstring& filepath)
{
	m_texture = std::make_unique<Texture>();
	return m_texture->Load(device, filepath);
}

bool Mesh::LoadTextureFromMemory(ID3D11Device* device, const unsigned char* data, int size)
{
	m_texture = std::make_unique<Texture>();
	return m_texture->LoadFromMemory(device, data, size);
}

void Mesh::SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
	m_vertices.assign(vertices, vertices + vertexCount);
	m_indices.assign(indices, indices + indexCount);
}

void Mesh::Init(ID3D11Device* device)
{
	// Create Vertex Buffer -> Canvas for draw vertex
	D3D11_BUFFER_DESC vbuffer_desc;
	ZeroMemory(&vbuffer_desc, sizeof(vbuffer_desc));

	vbuffer_desc.Usage = D3D11_USAGE_DEFAULT;  //write access: access by CPU and GPU
	vbuffer_desc.ByteWidth = sizeof(VERTEX) * (UINT) m_vertices.size(); //size is the VERTEX struct * vertices.size()
	vbuffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER; //use as a vertex buffer
	vbuffer_desc.CPUAccessFlags = 0; // allow CPU to write in buffer

	D3D11_SUBRESOURCE_DATA vData = {};
	ZeroMemory(&vData, sizeof(D3D11_SUBRESOURCE_DATA));
	vData.pSysMem = m_vertices.data();

	HRESULT hr = device->CreateBuffer(&vbuffer_desc, &vData, m_pVBuffer.GetAddressOf()); // create the buffer for vertex
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create vertex Buffer failed", L"Error", MB_OK);
	}

	// Create Index Buffer -> Canvas to identify how to draw the 3D object
	CD3D11_BUFFER_DESC iDesc = {};
	ZeroMemory(&iDesc, sizeof(CD3D11_BUFFER_DESC));
	iDesc.Usage = D3D11_USAGE_DEFAULT;
	iDesc.ByteWidth = sizeof(UINT) * (UINT)m_indices.size();
	iDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA iData;
	ZeroMemory(&iData, sizeof(D3D11_SUBRESOURCE_DATA));
	iData.pSysMem = m_indices.data();
	iData.SysMemPitch = 0;
	iData.SysMemSlicePitch = 0;

	hr = device->CreateBuffer(
		&iDesc,
		&iData,
		m_pIBuffer.GetAddressOf()
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create index Buffer failed", L"Error", MB_OK);
	}

	m_material = std::make_unique<Material>();
}

void Mesh::Draw(ID3D11DeviceContext* context) const
{
	// bind shader pair + b2 (shininess) from material
	if (m_material) m_material->Bind(context);
	

	if (m_texture)
	{
		m_texture->Bind(context, 0);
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
	context->DrawIndexed((UINT)m_indices.size(), 0, 0);
}