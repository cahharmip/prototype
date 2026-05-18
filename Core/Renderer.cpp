#include "Renderer.h"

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
}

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

	size_t destSize = 4096;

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

	// Create Vertex Buffer -> Canvas for draw vertex
	D3D11_BUFFER_DESC buffer_desc;
	ZeroMemory(&buffer_desc, sizeof(buffer_desc));

	buffer_desc.Usage = D3D11_USAGE_DYNAMIC;  //write access: access by CPU and GPU
	buffer_desc.ByteWidth = sizeof(VERTEX) * destSize; //size is the VERTEX struct * 4096 (4096 vertex)
	buffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER; //use as a vertex buffer
	buffer_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; // allow CPU to write in buffer

	hr = device->CreateBuffer(&buffer_desc, NULL, pVBuffer.GetAddressOf()); // create the buffer for vertex
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create vertex Buffer failed", L"Error", MB_OK);
		return;
	}

	// Create index buffer
	unsigned short CubeIndices[] =
	{
		0,2,1, //-x
		1,2,3,

		4,5,6, //+x
		5,7,6,

		0,1,5, //-y
		0,5,4,

		2,6,7, //+y
		2,7,3,

		0,4,6, //-z
		0,6,2,

		1,3,7, //+z
		1,7,5,
	};

	m_indicesCount = ARRAYSIZE(CubeIndices);

	CD3D11_BUFFER_DESC iDesc = {};
	ZeroMemory(&iDesc, sizeof(CD3D11_BUFFER_DESC));
	iDesc.Usage = D3D11_USAGE_DEFAULT;
	iDesc.ByteWidth = sizeof(CubeIndices);
	iDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA iData;
	ZeroMemory(&iData, sizeof(D3D11_SUBRESOURCE_DATA));
	iData.pSysMem = CubeIndices;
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
		{"COLOR", 0 , DXGI_FORMAT_R32G32B32A32_FLOAT, 0 , 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};

	hr = device->CreateInputLayout(ied, ARRAYSIZE(ied), VS->GetBufferPointer(), VS->GetBufferSize(), &pLayout);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreateInputLayout failed", L"Error", MB_OK);
		return;
	}

	//set the shader objects
	context->VSSetShader(pVS.Get(), 0, 0);
	context->PSSetShader(pPS.Get(), 0, 0);
}

void Renderer::CreateVertice(ID3D11DeviceContext* context)
{
	// Create Vertex
	VERTEX myVertices[] =
	{
		{0.0f, 0.5f, 0.0f, {1.0f, 0.0f, 0.0f, 1.0f}},
		{0.35f, -0.5f, 0.0f, {0.0f, 1.0f, 0.0f, 1.0f}},
		{-0.35f, -0.5f, 0.0f, {0.0f, 0.0f, 1.0f, 1.0f}},
	};

	//Filling the vertex buffer -> copy the vertices into the buffer
	D3D11_MAPPED_SUBRESOURCE ms;
	context->Map(pVBuffer.Get(), NULL, D3D11_MAP_WRITE_DISCARD, NULL, &ms); // map the buffer
	memcpy(ms.pData, myVertices, sizeof(myVertices)); // copy the  data
	context->Unmap(pVBuffer.Get(), NULL); // unmap the bufer

	//Convert vertex struct to make GPU understand using ID3D11InputLayout
	context->IASetInputLayout(pLayout.Get());

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void Renderer::CreateCube(ID3D11DeviceContext* context)
{
	//Create cube geometry
	VERTEX cubeVertices[] =
	{
		{-0.5f,-0.5f,-0.5f, {1.0f, 0.0f, 0.0f, 1.0f}},
		{-0.5f,-0.5f, 0.5f, {0.0f, 1.0f, 0.0f, 1.0f}},
		{-0.5f, 0.5f,-0.5f, {0.0f, 0.0f, 1.0f, 1.0f}},
		{-0.5f, 0.5f, 0.5f, {1.0f, 1.0f, 0.0f, 1.0f}},

		{0.5f,-0.5f,-0.5f, {1.0f, 0.0f, 0.0f, 1.0f}},
		{0.5f,-0.5f, 0.5f, {0.0f, 1.0f, 0.0f, 1.0f}},
		{0.5f, 0.5f,-0.5f, {0.0f, 0.0f, 1.0f, 1.0f}},
		{0.5f, 0.5f, 0.5f, {1.0f, 1.0f, 0.0f, 1.0f}},
	};

	D3D11_MAPPED_SUBRESOURCE ms;
	context->Map(pVBuffer.Get(), NULL, D3D11_MAP_WRITE_DISCARD, NULL, &ms); // map the buffer
	memcpy(ms.pData, cubeVertices, sizeof(cubeVertices)); // copy the  data
	context->Unmap(pVBuffer.Get(), NULL); // unmap the bufer

	//Convert vertex struct to make GPU understand using ID3D11InputLayout
	context->IASetInputLayout(pLayout.Get());

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->IASetIndexBuffer(m_pIBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
}

void Renderer::Update(ID3D11DeviceContext* context, UINT width, UINT height)
{
	ConstantBufferData cbData;

	//World
	DirectX::XMStoreFloat4x4(&cbData.world, DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity()));

	//View
	DirectX::XMVECTOR eye = DirectX::XMVectorSet(2.0f, 0.7f, 1.5f, 0.0f);
	DirectX::XMVECTOR at = DirectX::XMVectorSet(0.0f, -0.1f, 0.0f, 0.0f);
	DirectX::XMVECTOR up = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	DirectX::XMStoreFloat4x4(&cbData.view, DirectX::XMMatrixTranspose(DirectX::XMMatrixLookAtRH(eye, at, up)));

	//Projection
	float aspect = (float)width / (float)height;
	DirectX::XMStoreFloat4x4(&cbData.projection, DirectX::XMMatrixTranspose(DirectX::XMMatrixPerspectiveFovRH(DirectX::XMConvertToRadians(70.0f), aspect, 0.01f, 100.0f)));

	//Send to GPU
	context->UpdateSubresource(m_pCBuffer.Get(), 0, nullptr, &cbData, 0, 0);
	context->VSSetConstantBuffers(0, 1, m_pCBuffer.GetAddressOf());
}

void Renderer::Draw(ID3D11DeviceContext* context)
{
	//context->Draw(m_indicesCount, 0);
	context->DrawIndexed(m_indicesCount, 0, 0);
}