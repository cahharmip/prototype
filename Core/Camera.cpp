#include "Camera.h"

Camera::Camera()
	:
	m_eye(2.0f, 0.7f, 1.5f),
	m_at(0.0f, -0.1f, 0.0f),
	m_up(0.0f, 1.0f, 0.0f),
	m_fovDegree(70.0f),
	m_nearZ(0.01f),
	m_farZ(100.0f)
{
	//nothing to do here
}

void Camera::SetPosition(float x, float y, float z) { m_eye = { x, y, z }; }
void Camera::SetTarget(float x, float y, float z) { m_at = { x, y, z }; }
void Camera::SetUp(float x, float y, float z) { m_up = { x, y, z }; }
void Camera::SetFOV(float fovDegrees) { m_fovDegree = fovDegrees; }
void Camera::SetClipPlanes(float nearZ, float farZ) 
{ 
	m_nearZ = nearZ; 
	m_farZ = farZ;
}

DirectX::XMMATRIX Camera::GetViewMatrix() const
{
	DirectX::XMVECTOR eye = DirectX::XMLoadFloat3(&m_eye);
	DirectX::XMVECTOR at = DirectX::XMLoadFloat3(&m_at);
	DirectX::XMVECTOR up = DirectX::XMLoadFloat3(&m_up);

	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixLookAtRH(eye, at, up)
	);
}

DirectX::XMMATRIX Camera::GetProjectionMatrix(UINT width, UINT height) const
{
	float aspect = static_cast<float>(width) / static_cast<float>(height);

	return DirectX::XMMatrixTranspose(
		DirectX::XMMatrixPerspectiveFovRH(
			DirectX::XMConvertToRadians(m_fovDegree),
			aspect,
			m_nearZ,
			m_farZ
		)
	);
}