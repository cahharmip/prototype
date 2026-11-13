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
	DirectX::XMFLOAT3 GetMovementDirection() const { return m_movement_direction; } // last non-zero move of the centre
	void SetEnable(bool newEnabled) { enabled = newEnabled; }
	bool IsEnabled() const { return enabled; }
	ColliderShape GetShape() const { return m_shape; }
	void SetShape(ColliderShape newShape) { m_shape = newShape; }
	virtual void SetCenter(DirectX::XMMATRIX worldSpace);
	void AddOnUpdate(onUpdateFunc func) { onUpdate.push_back(std::move(func)); }
	virtual void DrawDebug(HitboxDebugRenderer& debugRenderer) const = 0;
	void SetDebugColor(DirectX::XMFLOAT4 color) { m_debugColor = color; } // the debug draw's line colour (RGBA)
	ContactTracker<BaseCollider>& GetContactTracker() { return m_contact_tracker; }
protected:
	DirectX::XMFLOAT3 m_center{};
	DirectX::XMFLOAT3 m_movement_direction{};
	bool m_hasCenter = false;
	bool enabled = true;
	ColliderShape m_shape = ColliderShape::Sphere;
	DirectX::XMFLOAT4 m_debugColor{ 0, 1, 1, 0.7f }; // cyan, as before
	std::vector<onUpdateFunc> onUpdate{};
	ContactTracker<BaseCollider> m_contact_tracker;
};