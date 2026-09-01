#include "BaseCollider.h"

void BaseCollider::SetCenter(DirectX::XMMATRIX worldSpace)
{
	DirectX::XMStoreFloat3(&m_center, worldSpace.r[3]);
}
