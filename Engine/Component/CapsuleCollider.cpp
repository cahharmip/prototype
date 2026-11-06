#include "CapsuleCollider.h"
#include "../Core/GameObject.h"

CapsuleCollider::CapsuleCollider()
{
	m_shape = ColliderShape::Capsule;
}

void CapsuleCollider::Init(ID3D11Device* device)
{
	SetCenter(owner->transform->GetWorldMatrix());
}

void CapsuleCollider::Update(float deltaTime)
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
		SetCenter(owner->transform->GetWorldMatrix());
	}
}

void CapsuleCollider::SetCenter(DirectX::XMMATRIX worldSpace)
{
	BaseCollider::SetCenter(worldSpace); // m_center = the capsule's segment midpoint

	DirectX::XMVECTOR axis = DirectX::XMVector3TransformNormal(DirectX::XMLoadFloat3(&m_localAxis), worldSpace);
	axis = DirectX::XMVector3Normalize(axis);

	DirectX::XMVECTOR center = DirectX::XMLoadFloat3(&m_center);
	DirectX::XMVECTOR offsetWorld = DirectX::XMVector3TransformNormal(DirectX::XMLoadFloat3(&m_center_offset), worldSpace);
	center = DirectX::XMVectorAdd(center, offsetWorld);
	DirectX::XMVECTOR offset = DirectX::XMVectorScale(axis, m_halfHeight);

	DirectX::XMStoreFloat3(&m_pointA, DirectX::XMVectorAdd(center, offset));
	DirectX::XMStoreFloat3(&m_pointB, DirectX::XMVectorSubtract(center, offset));
}

void CapsuleCollider::DrawDebug(HitboxDebugRenderer& debugRenderer) const
{
	if (enabled)
	{
		debugRenderer.DrawCapsule(m_pointA, m_pointB, m_radius, { 0, 1, 1, 0.7f });
	}
}
