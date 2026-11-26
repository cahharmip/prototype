#include "Renderer.h"
#include "../Component/Transform.h"

void Renderer::SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context)
{
	HRESULT hr;

	//create constant buffer - b0
	CD3D11_BUFFER_DESC frameDesc = {};
	ZeroMemory(&frameDesc, sizeof(frameDesc));
	frameDesc.Usage = D3D11_USAGE_DEFAULT;
	frameDesc.ByteWidth = sizeof(FrameBufferData);
	frameDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	hr = device->CreateBuffer(
		&frameDesc,
		nullptr,
		m_frameBuffer.GetAddressOf()
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreateBuffer (b0) failed", L"Error", MB_OK);
	}

	//create constant buffer - b1
	CD3D11_BUFFER_DESC objectDesc = {};
	ZeroMemory(&objectDesc, sizeof(objectDesc));
	objectDesc.Usage = D3D11_USAGE_DEFAULT;
	objectDesc.ByteWidth = sizeof(ObjectBufferData);
	objectDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	hr = device->CreateBuffer(
		&objectDesc,
		nullptr,
		m_objectBuffer.GetAddressOf()
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"CreateBuffer (b1) failed", L"Error", MB_OK);
	}
}

void Renderer::UpdateFrame(ID3D11DeviceContext* context, DirectX::XMMATRIX view, DirectX::XMMATRIX projection, DirectX::XMFLOAT3 lightDirection, DirectX::XMFLOAT4 lightColor, DirectX::XMFLOAT4 ambientColor, DirectX::XMFLOAT3 cameraPos)
{
	FrameBufferData frameData = {};
	//View
	DirectX::XMStoreFloat4x4(&frameData.view, view);

	//Projection
	DirectX::XMStoreFloat4x4(&frameData.projection, projection);

	//Setup Ligth to cbData
	frameData.lightDir = lightDirection;
	frameData.lightColor = lightColor;
	frameData.ambientColor = ambientColor;
	frameData.cameraPos = cameraPos;
	frameData.padding = 0.0f;
	frameData.saturation = m_saturation;
	frameData.skyColor = m_sky;
	frameData.groundColor = m_ground;
	frameData.fillDir = m_fillDir;
	frameData.fillColor = m_fillColor;
	frameData.fogColorDensity = m_fogColorDensity;
	frameData.fogSunColorFalloff = m_fogSunColorFalloff;
	frameData.fogParams = m_fogParams;
	m_sky = m_ground = m_fillColor = {}; // used once: set again every frame by the scene that wants it
	m_fogColorDensity = m_fogSunColorFalloff = m_fogParams = {};
	frameData.rimColorEnv = m_rimColorEnv;
	frameData.materialParams = m_materialParams;
	m_rimColorEnv = m_materialParams = {};


	//Send to GPU
	context->UpdateSubresource(m_frameBuffer.Get(), 0, nullptr, &frameData, 0, 0);
	context->VSSetConstantBuffers(0, 1, m_frameBuffer.GetAddressOf());
	context->PSSetConstantBuffers(0, 1, m_frameBuffer.GetAddressOf());
}

void Renderer::UpdateObject(ID3D11DeviceContext* context, DirectX::XMMATRIX world)
{
	ObjectBufferData data = {};
	DirectX::XMStoreFloat4x4(&data.world, DirectX::XMMatrixTranspose(world));

	context->UpdateSubresource(m_objectBuffer.Get(), 0, nullptr, &data, 0, 0);
	context->VSSetConstantBuffers(1, 1, m_objectBuffer.GetAddressOf());
}
