#pragma once
#include "BaseCollider.h"

class CapsuleCollider : public BaseCollider
{
public:
	CapsuleCollider();
	~CapsuleCollider() override = default;
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
	void SetCenter(DirectX::XMMATRIX worldSpace) override;

	float GetRadius() const { return m_radius; }
	void SetRadius(float newRad) { m_radius = newRad; }

	// Half the distance between the two end points, measured along m_localAxis.
	float GetHalfHeight() const { return m_halfHeight; }
	void SetHalfHeight(float newHalfHeight) { m_halfHeight = newHalfHeight; }
	void SetCenterOffset(DirectX::XMFLOAT3 offset) { m_center_offset = offset; } //WorldSpace

	// Axis in the bone's local space the capsule extends along (e.g. the blade direction).
	void SetLocalAxis(DirectX::XMFLOAT3 axis) { m_localAxis = axis; }

	DirectX::XMFLOAT3 GetPointA() const { return m_pointA; }
	DirectX::XMFLOAT3 GetPointB() const { return m_pointB; }

	void DrawDebug(HitboxDebugRenderer& debugRenderer) const override;
private:
	float m_radius = 0.15f;
	float m_halfHeight = 0.5f;
	DirectX::XMFLOAT3 m_center_offset{};
	DirectX::XMFLOAT3 m_localAxis{ 0.0f, 1.0f, 0.0f };
	DirectX::XMFLOAT3 m_pointA{};
	DirectX::XMFLOAT3 m_pointB{};
};
