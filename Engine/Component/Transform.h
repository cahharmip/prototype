#pragma once
#include "../../pch.h"
#include "Component.h"

class Transform : public Component
{
public:
	Transform();

	void SetPosition(float x, float y, float z);
	void SetPosition(DirectX::XMFLOAT3 pos);
	void SetRotation(float x, float y, float z); //euler degrees
	void SetRotation(DirectX::XMFLOAT3 rot); //euler degrees
	void SetScale(float x, float y, float z);
	void SetParent(GameObject* newParent);
	DirectX::XMFLOAT3 GetRotation() const;
	DirectX::XMFLOAT3 GetPosition() const;
	DirectX::XMMATRIX GetWorldMatrix() const;
private:
	DirectX::XMFLOAT3 m_position = { 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_rotation = { 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_scale = {1.0f, 1.0f, 1.0f};
	GameObject* m_parent;
};