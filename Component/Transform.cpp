#include "Transform.h"

Transform::Transform()
	:
	m_position(0.0f, 0.0f, 0.0f),
	m_rotation(0.0f, 0.0f, 0.0f),
	m_scale(1.0f, 1.0f, 1.0f)
{
}

void Transform::SetPosition(float x, float y, float z)
{
	m_position = { x, y, z }; 
}

void Transform::SetPosition(DirectX::XMFLOAT3 pos)
{
	m_position = { pos.x, pos.y, pos.z };
}

void Transform::SetRotation(float x, float y, float z)
{
	m_rotation = { x, y, z };
}

void Transform::SetRotation(DirectX::XMFLOAT3 rot)
{
	m_rotation = { rot.x, rot.y, rot.z };
}

void Transform::SetScale(float x, float y, float z)
{
	m_scale = { x, y, z };
}

void Transform::SetParent(GameObject* newParent)
{
	m_parent = newParent;
}

DirectX::XMFLOAT3 Transform::GetPosition() const
{
	return m_position;
}

DirectX::XMFLOAT3 Transform::GetRotation() const
{
	return m_rotation;
}

DirectX::XMMATRIX Transform::GetWorldMatrix() const
{
	if (m_parent != nullptr)
	{

	}

	DirectX::XMMATRIX translation = DirectX::XMMatrixTranslation(m_position.x, m_position.y, m_position.z);
	DirectX::XMMATRIX rotationQuantanion = DirectX::XMMatrixRotationRollPitchYaw(
		DirectX::XMConvertToRadians(m_rotation.x),
		DirectX::XMConvertToRadians(m_rotation.y),
		DirectX::XMConvertToRadians(m_rotation.z)
	);
	DirectX::XMMATRIX scale = DirectX::XMMatrixScaling(m_scale.x, m_scale.y, m_scale.z);

	return DirectX::XMMatrixTranspose(scale * rotationQuantanion * translation);
}