#include "BaseCollider.h"

void BaseCollider::Update(float deltatime)
{
	//TODO:calculate center delta for direction vector
	if (onUpdate.size() != 0)
	{
		for (auto& onUpdateFunc : onUpdate)
		{
			onUpdateFunc(deltatime);
		}
	}
}

void BaseCollider::SetCenter(DirectX::XMMATRIX worldSpace)
{
	DirectX::XMFLOAT3 previous = m_center;
	DirectX::XMStoreFloat3(&m_center, worldSpace.r[3]);
	// the move since the last placement = where a fist was heading when it hits. Only a real move counts: a
	// second placement in the same frame (same spot) or a frozen frame (hit stop) keeps the last direction.
	DirectX::XMFLOAT3 d{ m_center.x - previous.x, m_center.y - previous.y, m_center.z - previous.z };
	if (m_hasCenter && d.x * d.x + d.y * d.y + d.z * d.z > 1e-10f) m_movement_direction = d;
	m_hasCenter = true;
}
