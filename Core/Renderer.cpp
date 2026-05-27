#include "Renderer.h"
#include "../Component/Transform.h"

/*
void SetSimpleShader(HRESULT &hr, Microsoft::WRL::ComPtr<ID3D10Blob> &VS, Microsoft::WRL::ComPtr<ID3D10Blob> &PS)
{
	//load and complie shader
	hr = D3DCompileFromFile(
		L"Shader/shaders.hlsl",
		0,
		0,
		"VShader",
		"vs_5_0",
		0,
		0,
		&VS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Complie shaders vertex failed", L"Error", MB_OK);
		return;
	}

	hr = D3DCompileFromFile(
		L"Shader/shaders.hlsl",
		0,
		0,
		"PShader",
		"ps_5_0",
		0,
		0,
		&PS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Complie shaders pixel failed", L"Error", MB_OK);
		return;
	}
}*/

void SetCubeShader(HRESULT& hr, Microsoft::WRL::ComPtr<ID3D10Blob>& VS, Microsoft::WRL::ComPtr<ID3D10Blob>& PS)
{
	//load and complie shader
	hr = D3DCompileFromFile(
		L"Shader/CubeVertexShader.hlsl",
		0,
		0,
		"main",
		"vs_5_0",
		0,
		0,
		&VS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Complie cube shaders vertex failed", L"Error", MB_OK);
		return;
	}

	hr = D3DCompileFromFile(
		L"Shader/CubePixelShader.hlsl",
		0,
		0,
		"main",
		"ps_5_0",
		0,
		0,
		&PS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Complie cube shaders pixel failed", L"Error", MB_OK);
		return;
	}
}

void Renderer::SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context)
{
	HRESULT hr;
	Microsoft::WRL::ComPtr<ID3D10Blob> VS;
	Microsoft::WRL::ComPtr<ID3D10Blob> PS;

	//SetSimpleShader(hr, VS, PS);
	SetCubeShader(hr, VS, PS);

	// encapsulate both shaders into shader objects
	hr = device->CreateVertexShader(
		VS->GetBufferPointer(),
		VS->GetBufferSize(),
		NULL,
		&pVS
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreateVertexShader failed", L"Error", MB_OK);
		return;
	}

	hr = device->CreatePixelShader(
		PS->GetBufferPointer(),
		PS->GetBufferSize(),
		NULL,
		&pPS
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreatePixelShader failed", L"Error", MB_OK);
		return;
	}

	//create constant buffer
	CD3D11_BUFFER_DESC cDesc = {};
	ZeroMemory(&cDesc, sizeof(cDesc));
	cDesc.Usage = D3D11_USAGE_DEFAULT;
	cDesc.ByteWidth = sizeof(ConstantBufferData);
	cDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	hr = device->CreateBuffer(
		&cDesc,
		nullptr,
		m_pCBuffer.GetAddressOf()
	);
	
	//create input layout object
	D3D11_INPUT_ELEMENT_DESC ied[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0 , DXGI_FORMAT_R32G32B32A32_FLOAT, 0 , D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA},
	};

	hr = device->CreateInputLayout(ied, ARRAYSIZE(ied), VS->GetBufferPointer(), VS->GetBufferSize(), &pLayout);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreateInputLayout failed", L"Error", MB_OK);
		return;
	}

	//Convert vertex struct to make GPU understand using ID3D11InputLayout
	context->IASetInputLayout(pLayout.Get());
	//set the shader objects
	context->VSSetShader(pVS.Get(), 0, 0);
	context->PSSetShader(pPS.Get(), 0, 0);
}

void Renderer::Update(ID3D11DeviceContext* context, DirectX::XMMATRIX world, DirectX::XMMATRIX view, DirectX::XMMATRIX projection, DirectX::XMFLOAT3 lightDirection, DirectX::XMFLOAT4 lightColor, DirectX::XMFLOAT4 ambientColor)
{
	ConstantBufferData cbData = {};
	//World
	DirectX::XMStoreFloat4x4(&cbData.world, world);

	//View
	DirectX::XMStoreFloat4x4(&cbData.view, view);

	//Projection
	DirectX::XMStoreFloat4x4(&cbData.projection, projection);

	//Setup Ligth to cbData
	cbData.lightDir = lightDirection;
	cbData.lightColor = lightColor;
	cbData.ambientColor = ambientColor;
	cbData.padding = 0.0f;

	//Send to GPU
	context->UpdateSubresource(m_pCBuffer.Get(), 0, nullptr, &cbData, 0, 0);
	context->VSSetConstantBuffers(0, 1, m_pCBuffer.GetAddressOf());
	context->PSSetConstantBuffers(0, 1, m_pCBuffer.GetAddressOf());
}
