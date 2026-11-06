#pragma once
#include "Component.h"
#include "../Core/HitboxDebugRenderer.h"
#include "ContactTracker.h"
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
	virtual void Update(float deltatime) override;
	using onUpdateFunc = std::function<void(float deltatime)>;
	DirectX::XMFLOAT3 GetCenterPosition() const { return m_center; }
	void SetEnable(bool newEnabled) { enabled = newEnabled; }
	bool IsEnabled() const { return enabled; }
	ColliderShape GetShape() const { return m_shape; }
	void SetShape(ColliderShape newShape) { m_shape = newShape; }
	virtual void SetCenter(DirectX::XMMATRIX worldSpace);
	void AddOnUpdate(onUpdateFunc func) { onUpdate.push_back(std::move(func)); }
	virtual void DrawDebug(HitboxDebugRenderer& debugRenderer) const = 0;
	ContactTracker<BaseCollider>& GetContactTracker() { return m_contact_tracker; }
protected:
	DirectX::XMFLOAT3 m_center{};
	DirectX::XMFLOAT3 m_movement_direction{};
	bool enabled = true;
	ColliderShape m_shape = ColliderShape::Sphere;
	std::vector<onUpdateFunc> onUpdate{};
	ContactTracker<BaseCollider> m_contact_tracker;
};