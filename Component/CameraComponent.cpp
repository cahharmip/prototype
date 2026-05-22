#include "CameraComponent.h"
#include "../Core/InputManager.h"

void CameraComponent::Update(float deltatime)
{
	InputManager& input = InputManager::Get();

	float yawRad = DirectX::XMConvertToRadians(m_yaw);
	float pitchRad = DirectX::XMConvertToRadians(m_pitch);

	DirectX::XMFLOAT3 forward = {
		cosf(pitchRad) * sinf(yawRad),
		sinf(pitchRad),
		cosf(pitchRad) * cosf(yawRad)
	};

	DirectX::XMFLOAT3 right = {
		cosf(yawRad),
		0.0f,
		-sinf(yawRad)
	};

	float speed = m_moveSpeed * deltatime;

	if (input.IsKeyDown('W'))
	{
		m_eye.x += forward.x * speed;
		m_eye.y += forward.y * speed;
		m_eye.z += forward.z * speed;
	}
	if (input.IsKeyDown('S'))
	{
		m_eye.x -= forward.x * speed;
		m_eye.y -= forward.y * speed;
		m_eye.z -= forward.z * speed;
	}
	if (input.IsKeyDown('D'))
	{
		m_eye.x += right.x * speed;
		m_eye.y += right.x * speed;
		m_eye.z += right.x * speed;
	}
	if (input.IsKeyDown('A'))
	{
		m_eye.x -= right.x * speed;
		m_eye.y -= right.y * speed;
		m_eye.z -= right.z * speed;
	}
	if (input.IsKeyDown('E')) { m_eye.y += speed; }
	if (input.IsKeyDown('Q')) { m_eye.y -= speed; }

	m_yaw += input.GetMouseDeltaX() * m_lookSpeed;
	m_pitch += -input.GetMouseDeltaX() * m_lookSpeed;

	if (m_pitch > 89.0f)
	{
		m_pitch = 89.0f;
	}

	if (m_pitch < -89.0f)
	{
		m_pitch = -89.0f;
	}

	UpdateTarget();
}

void CameraComponent::UpdateTarget()
{
	float yawRad = DirectX::XMConvertToRadians(m_yaw);
	float pitchRad = DirectX::XMConvertToRadians(m_pitch);

	m_at.x = m_eye.x + cosf(pitchRad) * sinf(yawRad);
	m_at.y = m_eye.y + sinf(pitchRad);
	m_at.z = m_eye.z + cosf(pitchRad) * cosf(yawRad);
}

DirectX::XMMATRIX CameraComponent::GetViewMatrix() const
{
	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixLookAtLH(
			DirectX::XMLoadFloat3(&m_eye),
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
