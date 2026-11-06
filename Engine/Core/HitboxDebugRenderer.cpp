#include "HitboxDebugRenderer.h"

using namespace DirectX;

bool HitboxDebugRenderer::Init(ID3D11Device* device, const wchar_t* shaderDir)
{
	std::wstring vsPath = std::wstring(shaderDir) + L"DebugVs.hlsl";
	std::wstring psPath = std::wstring(shaderDir) + L"DebugPs.hlsl";

	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
	HRESULT hr;

	hr = D3DCompileFromFile(vsPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "vs_5_0", 0, 0, &vsBlob, &errBlob);
	if (FAILED(hr))
	{
		MessageBox(nullptr, vsPath.c_str(), L"HitboxDebugRenderer: VS not found", MB_OK);
		return false;
	}

	hr = D3DCompileFromFile(psPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &psBlob, &errBlob);
	if (FAILED(hr))
	{
		MessageBox(nullptr, psPath.c_str(), L"HitboxDebugRenderer: PS not found", MB_OK);
		return false;
	}

	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_VS);
	device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_PS);

	D3D11_INPUT_ELEMENT_DESC ied[] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0}
	};
	device->CreateInputLayout(ied, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout);

	D3D11_BUFFER_DESC bd = {};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(LineVertex) * MAX_VERTICES;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&bd, nullptr, &m_vertices_buffer);

	D3D11_RASTERIZER_DESC rd = {};
	rd.FillMode = D3D11_FILL_WIREFRAME;
	rd.CullMode = D3D11_CULL_NONE;
	device->CreateRasterizerState(&rd, &m_wire_rasterizer_state);

	return true;
}

void HitboxDebugRenderer::DrawSphere(XMFLOAT3 center, float radius, XMFLOAT4 color)
{
	XMFLOAT3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
	AddCircle(center, X, Y, radius, color);
	AddCircle(center, X, Z, radius, color);
	AddCircle(center, Y, Z, radius, color);
}

void HitboxDebugRenderer::DrawCapsule(XMFLOAT3 pointA, XMFLOAT3 pointB, float radius, XMFLOAT4 color)
{
	XMVECTOR A = XMLoadFloat3(&pointA);
	XMVECTOR B = XMLoadFloat3(&pointB);
	XMVECTOR axis = XMVectorSubtract(B, A);
	if (XMVectorGetX(XMVector3LengthSq(axis)) < 1e-8f)
	{
		DrawSphere(pointA, radius, color);
		return;
	}
	axis = XMVector3Normalize(axis);

	XMVECTOR worldUp = fabsf(XMVectorGetX(XMVector3Dot(axis, XMVectorSet(0, 1, 0, 0)))) < 0.99f
		? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0);
	XMVECTOR perp1 = XMVector3Normalize(XMVector3Cross(axis, worldUp));
	XMVECTOR perp2 = XMVector3Cross(axis, perp1);

	XMFLOAT3 axisF, perp1F, perp2F;
	XMStoreFloat3(&axisF, axis);
	XMStoreFloat3(&perp1F, perp1);
	XMStoreFloat3(&perp2F, perp2);

	// collar ring at each end + a circle hinting at each rounded cap
	AddCircle(pointA, perp1F, perp2F, radius, color);
	AddCircle(pointB, perp1F, perp2F, radius, color);
	AddCircle(pointA, axisF, perp1F, radius, color);
	AddCircle(pointB, axisF, perp1F, radius, color);

	// four straight sides connecting the two caps
	for (int i = 0; i < 4; ++i)
	{
		float a = XM_PIDIV2 * i;
		XMVECTOR offset = XMVectorAdd(XMVectorScale(perp1, radius * cosf(a)), XMVectorScale(perp2, radius * sinf(a)));
		XMFLOAT3 sideA, sideB;
		XMStoreFloat3(&sideA, XMVectorAdd(A, offset));
		XMStoreFloat3(&sideB, XMVectorAdd(B, offset));
		AddLine(sideA, sideB, color);
	}
}

void HitboxDebugRenderer::Flush(ID3D11DeviceContext* context)
{
	if (m_lines.empty()) return;

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	context->Map(m_vertices_buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	memcpy(mapped.pData, m_lines.data(), sizeof(LineVertex) * m_lines.size());
	context->Unmap(m_vertices_buffer.Get(), 0);

	UINT stride = sizeof(LineVertex), offset = 0;
	context->IASetInputLayout(m_layout.Get());
	context->IASetVertexBuffers(0, 1, m_vertices_buffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
	context->VSSetShader(m_VS.Get(), nullptr, 0);
	context->PSSetShader(m_PS.Get(), nullptr, 0);
	context->RSSetState(m_wire_rasterizer_state.Get());

	context->Draw((UINT)m_lines.size(), 0);

	context->RSSetState(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_lines.clear();
}

void HitboxDebugRenderer::AddCircle(XMFLOAT3 center, XMFLOAT3 axisX, XMFLOAT3 axisY, float radius, XMFLOAT4 col, int segments)
{
	XMVECTOR C = XMLoadFloat3(&center);
	XMVECTOR X = XMLoadFloat3(&axisX);
	XMVECTOR Y = XMLoadFloat3(&axisY);
	XMFLOAT3 prev;
	XMStoreFloat3(&prev, C + (X * radius));
	for (int i = 1; i <= segments; ++i)
	{
		float a = XM_2PI * i / segments;
		XMFLOAT3 next;
		XMStoreFloat3(&next, C + X * (radius * cosf(a)) + Y * (radius * sinf(a)));
		AddLine(prev, next, col);
		prev = next;
	}
}

void HitboxDebugRenderer::AddLine(XMFLOAT3 a, XMFLOAT3 b, XMFLOAT4 color)
{
	if (m_lines.size() + 2 > MAX_VERTICES) return;
	m_lines.push_back({ a, color });
	m_lines.push_back({ b, color });
}
