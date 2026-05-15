#include "Renderer.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

void Renderer::CreatePipeline(Microsoft::WRL::ComPtr<ID3D11Device> device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> context)
{
	HRESULT hr;
	ID3D10Blob* PS;
	//load and complie shader
	hr = D3DCompileFromFile(
		L"shaders.hlsl",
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
		//Handle device interface creation failure if it occcurs.
		//For example, reduce the feature level requirement, or fail over.
		MessageBox(nullptr, L"Complie shaders vertex failed", L"Error", MB_OK);
		return;
	}

	hr = D3DCompileFromFile(
		L"shaders.hlsl",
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
		//Handle device interface creation failure if it occcurs.
		//For example, reduce the feature level requirement, or fail over.
		MessageBox(nullptr, L"Complie shaders pixel failed", L"Error", MB_OK);
		return;
	}

	// encapsulate both shaders into shader objefcts
	device->CreateVertexShader(
		VS->GetBufferPointer(),
		VS->GetBufferSize(),
		NULL,
		&pVS
	);

	device->CreatePixelShader(
		PS->GetBufferPointer(),
		PS->GetBufferSize(),
		NULL,
		&pPS
	);

	//set the shader objects
	context->VSSetShader(pVS.Get(), 0, 0);
	context->PSSetShader(pPS.Get(), 0, 0);

}

void Renderer::CreateVerticeAndDraw(Microsoft::WRL::ComPtr<ID3D11Device> device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> context)
{
	// Create Vertex
	VERTEX myVertices[] =
	{
		{0.0f, 0.5f, 0.0f, {1.0f, 0.0f, 0.0f, 1.0f}},
		{0.35f, -0.5f, 0.0f, {0.0f, 1.0f, 0.0f, 1.0f}},
		{-0.35f, -0.5f, 0.0f, {0.0f, 0.0f, 1.0f, 1.0f}},
	};


	// Create Vertex Buffer -> Canvas for draw vertex
	Microsoft::WRL::ComPtr<ID3D11Buffer> pVBuffer;

	D3D11_BUFFER_DESC buffer_desc;
	ZeroMemory(&buffer_desc, sizeof(buffer_desc));

	buffer_desc.Usage = D3D11_USAGE_DYNAMIC;  //write access: access by CPU and GPU
	buffer_desc.ByteWidth = sizeof(VERTEX) * 3; //size is the VERTEX struct * 3
	buffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER; //use as a vertex buffer
	buffer_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; // allow CPU to write in buffer

	device->CreateBuffer(&buffer_desc, NULL, pVBuffer.GetAddressOf()); // create the buffer for vertex

	//Filling the vertex buffer -> copy the vertices into the buffer
	D3D11_MAPPED_SUBRESOURCE ms;
	context->Map(pVBuffer.Get(), NULL, D3D11_MAP_WRITE_DISCARD, NULL, &ms); // map the buffer
	memcpy(ms.pData, myVertices, sizeof(myVertices)); // copy the  data
	context->Unmap(pVBuffer.Get(), NULL); // unmap the bufer

	//Convert vertex struct to make GPU understand using ID3D11InputLayout

	//create input layout object
	D3D11_INPUT_ELEMENT_DESC ied[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0 , DXGI_FORMAT_R32G32B32A32_FLOAT, 0 , 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};

	device->CreateInputLayout(ied, 2, VS->GetBufferPointer(), VS->GetBufferSize(), &pLayout);
	context->IASetInputLayout(pLayout.Get());

	UINT stride = sizeof(VERTEX);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, pVBuffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->Draw(3, 0);
}