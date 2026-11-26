#pragma once
#include "Component.h"

enum LightType
{
	Directional = 0,
	ambient,
};

class LightComponent : public Component
{
public:
	void Init(ID3D11Device* device) override;
	DirectX::XMFLOAT3 GetDirection() const { return m_direction; }
	DirectX::XMFLOAT4 GetColor() const { return m_color; }
	DirectX::XMFLOAT4 GetAmbient() const { return m_ambient; }
	void SetDirection(DirectX::XMFLOAT3 direction) { m_direction = direction; }
	void SetColor(DirectX::XMFLOAT4 color) { m_color = color; }
private:
	DirectX::XMFLOAT3 m_direction;
	DirectX::XMFLOAT4 m_color;
	DirectX::XMFLOAT4 m_ambient;
	float m_intensity = 1.0f;
	LightType type = LightType::Directional;
};