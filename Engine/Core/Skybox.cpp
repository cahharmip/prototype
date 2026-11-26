#include "Skybox.h"
#include "../Shader/ShaderSlots.hlsli"

bool Skybox::Init(ID3D11Device* device, const std::string faces[6])
{
	if (!m_cubemap.Load(device, faces)) return false;
	if (!m_material.Create(device, L"Engine/Shader/SkyboxVertexShader.hlsl", L"Engine/Shader/SkyboxPixelShader.hlsl")) return false;

	VERTEX v[8] = {
		{ {-1,-1,-1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ { 1,-1,-1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ { 1, 1,-1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ {-1, 1,-1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ {-1,-1, 1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ { 1,-1, 1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ { 1, 1, 1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
		{ {-1, 1, 1}, {0,0}, {1,1,1,1}, {0,0,0}, {0,0,0,0}, {0,0,0,0} },
	};
	// winding chosen so each face is visible from inside the cube (camera sits at center)
	UINT idx[36] = {
		0,2,1, 0,3,2,   // -Z
		1,2,6, 1,6,5,   // +X
		5,6,7, 5,7,4,   // +Z
		4,7,3, 4,3,0,   // -X
		3,7,6, 3,6,2,   // +Y
		4,0,1, 4,1,5    // -Y
	};
	m_indexCount = 36;

	D3D11_BUFFER_DESC vbd = {};
	vbd.Usage = D3D11_USAGE_DEFAULT;
	vbd.ByteWidth = sizeof(v);
	vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	D3D11_SUBRESOURCE_DATA vsd = {};
	vsd.pSysMem = v;
	HRESULT hr = device->CreateBuffer(&vbd, &vsd, &m_vBuffer);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Skybox: Create vertex buffer failed", L"Error", MB_OK);
		return false;
	}

	D3D11_BUFFER_DESC ibd = {};
	ibd.Usage = D3D11_USAGE_DEFAULT;
	ibd.ByteWidth = sizeof(idx);
	ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
	D3D11_SUBRESOURCE_DATA isd = {};
	isd.pSysMem = idx;
	hr = device->CreateBuffer(&ibd, &isd, &m_iBuffer);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Skybox: Create index buffer failed", L"Error", MB_OK);
		return false;
	}

	D3D11_DEPTH_STENCIL_DESC dsd = {};
	dsd.DepthEnable = TRUE;
	dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; // never occludes anything drawn after it
	dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	hr = device->CreateDepthStencilState(&dsd, &m_noWriteDepthState);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Skybox: Create depth-stencil state failed", L"Error", MB_OK);
		return false;
	}

	return true;
}

void Skybox::Draw(ID3D11DeviceContext* context)
{
	context->OMSetDepthStencilState(m_noWriteDepthState.Get(), 0);

	m_material.Bind(context);
	m_cubemap.Bind(context, SLOT_TEX_BASE);

	UINT stride = sizeof(VERTEX), offset = 0;
	context->IASetVertexBuffers(0, 1, m_vBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_iBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->DrawIndexed(m_indexCount, 0, 0);

	context->OMSetDepthStencilState(nullptr, 0); // back to default for everything drawn after
}
