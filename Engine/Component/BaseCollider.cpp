#include "BaseCollider.h"

void BaseCollider::Update(float deltatime)
{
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
	DirectX::XMStoreFloat3(&m_center, worldSpace.r[3]);
}
