#pragma once
#include "../../pch.h"

class Camera 
{
public:
	Camera();

	void SetPosition(float x, float y, float z);
	void SetTarget(float x, float y, float z);
	void SetUp(float x, float y, float z);

	void SetFOV(float fovDegrees);
	void SetClipPlanes(float nearZ, float farZ);

	DirectX::XMMATRIX GetViewMatrix() const;
	DirectX::XMMATRIX GetProjectionMatrix(UINT width, UINT height) const;

private:
	DirectX::XMFLOAT3 m_eye;
	DirectX::XMFLOAT3 m_at;
	DirectX::XMFLOAT3 m_up;

	float m_fovDegree;
	float m_nearZ;
	float m_farZ;
};