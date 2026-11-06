#pragma once
#include "../../Types.h"

class Transform;

class Renderer 
{
public:
	void SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context);

	void UpdateFrame(ID3D11DeviceContext* context, DirectX::XMMATRIX view, DirectX::XMMATRIX projection, DirectX::XMFLOAT3 lightDirection, DirectX::XMFLOAT4 lightColor, DirectX::XMFLOAT4 ambientColor, DirectX::XMFLOAT3 cameraPos);
	void UpdateObject(ID3D11DeviceContext* context, DirectX::XMMATRIX world);

	void SetSaturation(float saturation) { m_saturation = saturation; }
private:
	float m_saturation = 1.0f;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameBuffer; //b0 - per frame
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_objectBuffer; //b1 - per object
};
