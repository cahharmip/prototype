#pragma once
#include "../pch.h"
#include "Component.h"

enum class CameraMode
{
	Orthographic,
	Perspective,

	NUM_OF_MODE
};

class CameraComponent: public Component
{
public:
	void Update(float deltatime) override;
	// both TRANSPOSED for the shaders' constant buffers (column-major): not for CPU math (use Right / Forward)
	DirectX::XMMATRIX GetShaderViewMatrix() const;
	DirectX::XMMATRIX GetProjectionMatrix(UINT width, UINT height) const;
	// the camera's own world axes, for CPU-side direction math (right-handed: it looks along Forward)
	DirectX::XMVECTOR Forward() const;
	DirectX::XMVECTOR Right() const;
	void SetCameraMode(CameraMode newMode) { m_mode = newMode; }
	void SetLookAt(DirectX::XMFLOAT3 target) { m_at = target; } // overrides the yaw/pitch-derived look target computed in Update()
	void SetFov(float degrees) { m_fovDegree = degrees; }
	float GetFov() const { return m_fovDegree; }
	float GetNearZ() const { return m_nearZ; }
	float GetFarZ() const { return m_farZ; }
	float m_yaw = 0.0f;
	float m_pitch = 0.0f;

private:
	DirectX::XMFLOAT3 m_at = { 0.0f, 0.0f, 1.0f };
	DirectX::XMFLOAT3 m_up = { 0.0f, 1.0f, 0.0f };
	float m_fovDegree = 70.0f;
	float m_nearZ = 0.1f;
	float m_farZ = 10000.0f;
	void UpdateTarget();
	CameraMode m_mode = CameraMode::Perspective;
};