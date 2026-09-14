#pragma once
#include "Component.h"
#include "../Core/HitboxDebugRenderer.h"
#include <functional>

enum class ColliderShape
{
	Sphere,
	Capsule,
	NUM_OF_SHAPE
};

class BaseCollider : public Component
{
public:
	using onUpdateFunc = std::function<void()>;
	DirectX::XMFLOAT3 GetCenterPosition() const { return m_center; }
	void SetEnable(bool newEnabled) { enabled = newEnabled; }
	bool IsEnabled() const { return enabled; }
	ColliderShape GetShape() const { return m_shape; }
	void SetShape(ColliderShape newShape) { m_shape = newShape; }
	virtual void SetCenter(DirectX::XMMATRIX worldSpace);
	void SetOnUpdate(onUpdateFunc func) { onUpdate = func; }
	virtual void DrawDebug(HitboxDebugRenderer& debugRenderer) const = 0;
protected:
	DirectX::XMFLOAT3 m_center{};
	bool enabled = true;
	ColliderShape m_shape = ColliderShape::Sphere;
	onUpdateFunc onUpdate = nullptr;
};