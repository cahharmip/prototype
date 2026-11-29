#include "CameraComponent.h"
#include "../Core/GameObject.h"
#include "../Core/InputManager.h"

void CameraComponent::Update(float deltatime)
{
	InputManager& input = InputManager::Get();

	if (input.IsKeyPressed('V')) { input.SetCursorLocked(false); }
	if (input.IsKeyPressed('C')) { input.SetCursorLocked(true); }

	float yawRad = DirectX::XMConvertToRadians(m_yaw);
	float pitchRad = DirectX::XMConvertToRadians(m_pitch);
	DirectX::XMFLOAT3 pos = owner->transform->GetPosition();

	m_at.x = pos.x + cosf(pitchRad) * sinf(yawRad);
	m_at.y = pos.y + sinf(pitchRad);
	m_at.z = pos.z + cosf(pitchRad) * cosf(yawRad);
}

DirectX::XMVECTOR CameraComponent::Forward() const
{
	DirectX::XMFLOAT3 pos = owner->transform->GetPosition();
	const DirectX::XMVECTOR d = DirectX::XMVectorSubtract(DirectX::XMLoadFloat3(&m_at), DirectX::XMLoadFloat3(&pos));
	return DirectX::XMVector3Normalize(d);
}

DirectX::XMVECTOR CameraComponent::Right() const
{
	// right-handed: forward x up points right (the view matrix is LookAtRH with the same up)
	return DirectX::XMVector3Normalize(DirectX::XMVector3Cross(Forward(), DirectX::XMLoadFloat3(&m_up)));
}

DirectX::XMMATRIX CameraComponent::GetShaderViewMatrix() const
{
	DirectX::XMFLOAT3 pos = owner->transform->GetPosition();
	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixLookAtRH(
			DirectX::XMLoadFloat3(&pos),
			DirectX::XMLoadFloat3(&m_at),
			DirectX::XMLoadFloat3(&m_up)
		)
	);
}

DirectX::XMMATRIX CameraComponent::GetProjectionMatrix(UINT width, UINT height) const
{
	float aspect = (float)width / (float)height;

	if (m_mode == CameraMode::Perspective)
	{
		return DirectX::XMMatrixTranspose(
			DirectX::XMMatrixPerspectiveFovRH(
				DirectX::XMConvertToRadians(m_fovDegree),
				aspect,
				m_nearZ,
				m_farZ
			)
		);
	}
	else if (m_mode == CameraMode::Orthographic)
	{
		return DirectX::XMMatrixTranspose(
			DirectX::XMMatrixOrthographicRH(
				(float)width,
				(float)height,
				m_nearZ,
				m_farZ
			)
		);
	}

	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixPerspectiveFovRH(
			DirectX::XMConvertToRadians(m_fovDegree),
			aspect,
			m_nearZ,
			m_farZ
		)
	);
}
