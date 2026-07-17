#pragma once
#include "Component.h"
#include "../Core/HitboxDebugRenderer.h"

enum class ColliderShape
{
	Sphere,
	Capsule,
	NUM_OF_SHAPE
};

class BaseCollider : public Component
{
public:
	DirectX::XMFLOAT3 GetCenterPosition() const { return m_center; }
	void SetEnable(bool newEnabled) { enabled = newEnabled; }
	bool IsEnabled() const { return enabled; }
	ColliderShape GetShape() const { return m_shape; }
	void SetShape(ColliderShape newShape) { m_shape = newShape; }
	virtual void DrawDebug(HitboxDebugRenderer& debugRenderer) const = 0;
protected:
	DirectX::XMFLOAT3 m_center{};
	bool enabled = true;
	ColliderShape m_shape = ColliderShape::Sphere;
};