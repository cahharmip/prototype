#include "Mesh.h"

bool Mesh::Load(ID3D11Device* device, const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount)
{
	// Create Vertex Buffer -> Canvas for draw vertex
	D3D11_BUFFER_DESC vbuffer_desc;
	ZeroMemory(&vbuffer_desc, sizeof(vbuffer_desc));

	vbuffer_desc.Usage = D3D11_USAGE_DEFAULT;  //write access: access by CPU and GPU
	vbuffer_desc.ByteWidth = sizeof(VERTEX) * vertexCount; //size is the VERTEX struct * 4096 (4096 vertex)
	vbuffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER; //use as a vertex buffer
	vbuffer_desc.CPUAccessFlags = 0; // allow CPU to write in buffer

	D3D11_SUBRESOURCE_DATA vData = {};
	ZeroMemory(&vData, sizeof(D3D11_SUBRESOURCE_DATA));
	vData.pSysMem = vertices;

	HRESULT hr = device->CreateBuffer(&vbuffer_desc, &vData, m_pVBuffer.GetAddressOf()); // create the buffer for vertex
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create vertex Buffer failed", L"Error", MB_OK);
		return false;
	}

	// Create Index Buffer -> Canvas to identify how to draw the 3D object
	CD3D11_BUFFER_DESC iDesc = {};
	ZeroMemory(&iDesc, sizeof(CD3D11_BUFFER_DESC));
	iDesc.Usage = D3D11_USAGE_DEFAULT;
	iDesc.ByteWidth = sizeof(UINT) * indexCount;
	iDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA iData;
	ZeroMemory(&iData, sizeof(D3D11_SUBRESOURCE_DATA));
	iData.pSysMem = indices;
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
		return false;
	}

	m_indexCount = indexCount;
	return true;
}

void Mesh::Draw(ID3D11DeviceContext* context) const
{
	UINT stride = sizeof(VERTEX);
	UINT offset = 0;

	context->IASetVertexBuffers(0, 1, m_pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->DrawIndexed(m_indexCount, 0, 0);
}