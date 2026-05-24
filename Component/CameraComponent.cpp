#include "CameraComponent.h"
#include "../GameObject/GameObject.h"
#include "../Core/InputManager.h"

void CameraComponent::Update(float deltatime)
{
	UpdateTarget();
}

void CameraComponent::UpdateTarget()
{
	float yawRad = DirectX::XMConvertToRadians(m_yaw);
	float pitchRad = DirectX::XMConvertToRadians(m_pitch);
	DirectX::XMFLOAT3 pos = gameObject->transform->GetPosition();

	m_at.x = pos.x + cosf(pitchRad) * sinf(yawRad);
	m_at.y = pos.y + sinf(pitchRad);
	m_at.z = pos.z + cosf(pitchRad) * cosf(yawRad);
}

DirectX::XMMATRIX CameraComponent::GetViewMatrix() const
{
	DirectX::XMFLOAT3 pos = gameObject->transform->GetPosition();
	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixLookAtLH(
			DirectX::XMLoadFloat3(&pos),
			DirectX::XMLoadFloat3(&m_at),
			DirectX::XMLoadFloat3(&m_up)
		)
	);
}

DirectX::XMMATRIX CameraComponent::GetProjectionMatrix(UINT width, UINT height) const
{
	float aspect = (float)width / (float)height;
	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixPerspectiveFovLH(
		DirectX::XMConvertToRadians(m_fovDegree),
		aspect,
		m_nearZ,
		m_farZ
		)
	);
}
