#include "SphereCollider.h"
#include "../Core/GameObject.h"

SphereCollider::SphereCollider()
{
	m_shape = ColliderShape::Sphere;
}

void SphereCollider::Init(ID3D11Device* device)
{
	m_center = owner->transform->GetPosition();
	m_center.x = m_center.x + offset.x;
	m_center.y = m_center.y + offset.y;
	m_center.z = m_center.z + offset.z;
}

void SphereCollider::Update(float deltaTime)
{
	if (!enabled) return;
	if (onUpdate.size() > 0)
	{
		for (auto& onUpdateFunc : onUpdate)
		{
			onUpdateFunc(deltaTime);
		}
	}
	else
	{
		m_center = owner->transform->GetPosition();
		m_center.x = m_center.x + offset.x;
		m_center.y = m_center.y + offset.y;
		m_center.z = m_center.z + offset.z;
	}
}

void SphereCollider::DrawDebug(HitboxDebugRenderer& debugRenderer) const
{
	auto pos = m_center;
	if (enabled)
	{
		debugRenderer.DrawSphere(pos, m_radius, {0, 1, 1, 0.7f});
	}
}
