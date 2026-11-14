#pragma once
#include "../Types.h"

class Transform;

class Renderer 
{
public:
	void SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context);

	void UpdateFrame(ID3D11DeviceContext* context, DirectX::XMMATRIX view, DirectX::XMMATRIX projection, DirectX::XMFLOAT3 lightDirection, DirectX::XMFLOAT4 lightColor, DirectX::XMFLOAT4 ambientColor, DirectX::XMFLOAT3 cameraPos);
	void UpdateObject(ID3D11DeviceContext* context, DirectX::XMMATRIX world);

	void SetSaturation(float saturation) { m_saturation = saturation; }
	// Extra lighting for the NEXT UpdateFrame only (then back to none), so a scene that doesn't set it (the
	// title) keeps the single light. Hemisphere ambient: sky / ground colour; fill: a second directional light.
	void SetLightExtras(DirectX::XMFLOAT4 sky, DirectX::XMFLOAT4 ground, DirectX::XMFLOAT3 fillDir, DirectX::XMFLOAT4 fillColor)
	{
		m_sky = sky; m_ground = ground; m_fillDir = fillDir; m_fillColor = fillColor;
	}
private:
	float m_saturation = 1.0f;
	DirectX::XMFLOAT4 m_sky{}, m_ground{}, m_fillColor{};
	DirectX::XMFLOAT3 m_fillDir{ 0.0f, -1.0f, 0.0f };
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameBuffer; //b0 - per frame
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_objectBuffer; //b1 - per object
};
