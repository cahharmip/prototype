#include "../Component/BaseCollider.h"
#include "../Core/GameObject.h"
#include "../Component/SphereCollider.h"
#include "CollisionResolver.h"

bool CollisionResolver::ResolveCollision(GameObject* obj1, GameObject* obj2)
{
	BaseCollider* col1 = obj1->GetComponent<BaseCollider>();
	BaseCollider* col2 = obj2->GetComponent<BaseCollider>();
	if (col1 != nullptr && col2 != nullptr)
	{
		if (col1->GetShape() == ColliderShape::Sphere && col2->GetShape() == ColliderShape::Sphere)
		{
			return ResolveSphereAndSphereCollision(dynamic_cast<SphereCollider*>(col1), dynamic_cast<SphereCollider*>(col2));
		}
	}
	return false;
}

bool CollisionResolver::ResolveSphereAndSphereCollision(SphereCollider* col1, SphereCollider* col2)
{
	DirectX::XMFLOAT3 pos_c1 = col1->GetCenterPosition();
	DirectX::XMFLOAT3 pos_c2 = col2->GetCenterPosition();
	DirectX::XMVECTOR center1 = DirectX::XMLoadFloat3(&pos_c1);
	DirectX::XMVECTOR center2 = DirectX::XMLoadFloat3(&pos_c2);
	DirectX::XMVECTOR diff = DirectX::XMVectorSubtract(center2, center1);
	float r1 = col1->GetRadius();
	float r2 = col2->GetRadius();

	return DirectX::XMVectorGetX(DirectX::XMVector3Dot(diff, diff)) < (r1 + r2) * (r1 + r2);
}

