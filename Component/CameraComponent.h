#pragma once
#include "../../pch.h"
#include "Component.h"

class CameraComponent: public Component
{
public:
	void Update(float deltatime) override;
	DirectX::XMMATRIX GetViewMatrix() const;
	DirectX::XMMATRIX GetProjectionMatrix(UINT width, UINT height) const;

private:
	void UpdateTarget();

	DirectX::XMFLOAT3 m_eye = { 0.0f, 1.5f, -2.5f };
	DirectX::XMFLOAT3 m_at = { 0.0f, -0.1f, 0.0f };
	DirectX::XMFLOAT3 m_up = { 0.0f, 1.0f, 0.0f };

	float m_yaw = 0.0f;
	float m_pitch = -31.0f;
	float m_fovDegree = 70.0f;
	float m_nearZ = 0.01f;
	float m_farZ = 100.0f;
	float m_moveSpeed = 3.0f;
	float m_lookSpeed = 0.15f;
};