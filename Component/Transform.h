#pragma once
#include "../../pch.h"

class Transform
{
public:
	Transform();

	void SetPosition(float x, float y, float z);
	void SetRotation(float x, float y, float z); //euler degrees
	void SetScale(float x, float y, float z);

	DirectX::XMMATRIX GetWorldMatrix() const;
private:
	DirectX::XMFLOAT3 m_position;
	DirectX::XMFLOAT3 m_rotation;
	DirectX::XMFLOAT3 m_scale;
};