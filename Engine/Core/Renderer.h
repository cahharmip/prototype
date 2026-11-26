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
	// R04 height fog for the NEXT UpdateFrame only (like SetLightExtras): a scene that doesn't set it gets none
	// R05 rim light + sky reflections for the NEXT UpdateFrame only (a scene that doesn't set them: none)
	void SetMaterialGlobals(DirectX::XMFLOAT4 rimColorEnv, DirectX::XMFLOAT4 params) { m_rimColorEnv = rimColorEnv; m_materialParams = params; }
	void SetFog(DirectX::XMFLOAT4 colorDensity, DirectX::XMFLOAT4 sunColorFalloff, DirectX::XMFLOAT4 params)
	{
		m_fogColorDensity = colorDensity; m_fogSunColorFalloff = sunColorFalloff; m_fogParams = params;
	}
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
	DirectX::XMFLOAT4 m_fogColorDensity{}, m_fogSunColorFalloff{}, m_fogParams{};
	DirectX::XMFLOAT4 m_rimColorEnv{}, m_materialParams{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameBuffer; //b0 - per frame
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_objectBuffer; //b1 - per object
};
