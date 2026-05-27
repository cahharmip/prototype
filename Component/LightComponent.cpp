#include "LightComponent.h"
#include "../Core/GameObject.h"

void LightComponent::Init(ID3D11Device* device)
{
    DirectX::XMFLOAT3 rot = gameObject->transform->GetRotation();
    float pitch = DirectX::XMConvertToRadians(rot.x);
    float yaw = DirectX::XMConvertToRadians(rot.y);
    m_direction = {
        cosf(pitch) * sinf(yaw),
        -sinf(pitch),
        cosf(pitch) * cosf(yaw)
        };
	m_color = { 1.0f, 1.0f, 1.0f, 1.0f };
	m_ambient = { 0.15f, 0.15f, 0.15f, 1.0f };
	m_intensity = 1.0f;
}