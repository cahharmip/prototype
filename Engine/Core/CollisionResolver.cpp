#include "../Component/BaseCollider.h"
#include "../Core/GameObject.h"
#include "../Component/SphereCollider.h"
#include "../Component/CapsuleCollider.h"
#include "CollisionResolver.h"
#include <algorithm>

using namespace DirectX;

namespace
{
	// Closest point on segment [a, b] to point p.
	XMVECTOR ClosestPtPointSegment(XMVECTOR p, XMVECTOR a, XMVECTOR b)
	{
		XMVECTOR ab = b - a;
		float lenSq = XMVectorGetX(XMVector3Dot(ab, ab));
		if (lenSq < 1e-8f) return a;

		float t = XMVectorGetX(XMVector3Dot(p - a, ab)) / lenSq;
		t = std::clamp(t, 0.0f, 1.0f);
		return a + ab * t;
	}

	// Closest points c1 on [p1, q1] and c2 on [p2, q2] between the two segments.
	// Standard segment-segment closest point algorithm (Ericson, Real-Time Collision Detection).
	void ClosestPtSegmentSegment(XMVECTOR p1, XMVECTOR q1, XMVECTOR p2, XMVECTOR q2, XMVECTOR& c1, XMVECTOR& c2)
	{
		const float EPS = 1e-8f;
		XMVECTOR d1 = q1 - p1;
		XMVECTOR d2 = q2 - p2;
		XMVECTOR r = p1 - p2;
		float a = XMVectorGetX(XMVector3Dot(d1, d1));
		float e = XMVectorGetX(XMVector3Dot(d2, d2));
		float f = XMVectorGetX(XMVector3Dot(d2, r));

		float s, t;
		if (a <= EPS && e <= EPS)
		{
			c1 = p1; c2 = p2; return;
		}
		if (a <= EPS)
		{
			s = 0.0f;
			t = std::clamp(f / e, 0.0f, 1.0f);
		}
		else
		{
			float c = XMVectorGetX(XMVector3Dot(d1, r));
			if (e <= EPS)
			{
				t = 0.0f;
				s = std::clamp(-c / a, 0.0f, 1.0f);
			}
			else
			{
				float b = XMVectorGetX(XMVector3Dot(d1, d2));
				float denom = a * e - b * b;
				s = (denom != 0.0f) ? std::clamp((b * f - c * e) / denom, 0.0f, 1.0f) : 0.0f;

				t = (b * s + f) / e;
				if (t < 0.0f)
				{
					t = 0.0f;
					s = std::clamp(-c / a, 0.0f, 1.0f);
				}
				else if (t > 1.0f)
				{
					t = 1.0f;
					s = std::clamp((b - c) / a, 0.0f, 1.0f);
				}
			}
		}
		c1 = p1 + d1 * s;
		c2 = p2 + d2 * t;
	}
}

bool CollisionResolver::ResolveCollision(BaseCollider* col1, BaseCollider* col2)
{
	if (col1 != nullptr && col2 != nullptr && col1->IsEnabled() && col2->IsEnabled())
	{
		if (col1->GetShape() == ColliderShape::Sphere && col2->GetShape() == ColliderShape::Sphere)
		{
			return ResolveSphereAndSphereCollision(dynamic_cast<SphereCollider*>(col1), dynamic_cast<SphereCollider*>(col2));
		}
		if (col1->GetShape() == ColliderShape::Sphere && col2->GetShape() == ColliderShape::Capsule)
		{
			return ResolveSphereAndCapsuleCollision(dynamic_cast<SphereCollider*>(col1), dynamic_cast<CapsuleCollider*>(col2));
		}
		if (col1->GetShape() == ColliderShape::Capsule && col2->GetShape() == ColliderShape::Sphere)
		{
			return ResolveSphereAndCapsuleCollision(dynamic_cast<SphereCollider*>(col2), dynamic_cast<CapsuleCollider*>(col1));
		}
		if (col1->GetShape() == ColliderShape::Capsule && col2->GetShape() == ColliderShape::Capsule)
		{
			return ResolveCapsuleAndCapsuleCollision(dynamic_cast<CapsuleCollider*>(col1), dynamic_cast<CapsuleCollider*>(col2));
		}
	}
	return false;
}

bool CollisionResolver::ResolveCollision(GameObject* obj1, GameObject* obj2)
{
	BaseCollider* col1 = obj1->GetComponent<BaseCollider>();
	BaseCollider* col2 = obj2->GetComponent<BaseCollider>();
	if (col1 != nullptr && col2 != nullptr && col1->IsEnabled() && col2->IsEnabled())
	{
		if (col1->GetShape() == ColliderShape::Sphere && col2->GetShape() == ColliderShape::Sphere)
		{
			return ResolveSphereAndSphereCollision(dynamic_cast<SphereCollider*>(col1), dynamic_cast<SphereCollider*>(col2));
		}
		if (col1->GetShape() == ColliderShape::Sphere && col2->GetShape() == ColliderShape::Capsule)
		{
			return ResolveSphereAndCapsuleCollision(dynamic_cast<SphereCollider*>(col1), dynamic_cast<CapsuleCollider*>(col2));
		}
		if (col1->GetShape() == ColliderShape::Capsule && col2->GetShape() == ColliderShape::Sphere)
		{
			return ResolveSphereAndCapsuleCollision(dynamic_cast<SphereCollider*>(col2), dynamic_cast<CapsuleCollider*>(col1));
		}
		if (col1->GetShape() == ColliderShape::Capsule && col2->GetShape() == ColliderShape::Capsule)
		{
			return ResolveCapsuleAndCapsuleCollision(dynamic_cast<CapsuleCollider*>(col1), dynamic_cast<CapsuleCollider*>(col2));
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

bool CollisionResolver::ResolveSphereAndCapsuleCollision(SphereCollider* sphere, CapsuleCollider* capsule)
{
	XMFLOAT3 posSphere = sphere->GetCenterPosition();
	XMFLOAT3 posA = capsule->GetPointA();
	XMFLOAT3 posB = capsule->GetPointB();

	XMVECTOR p = XMLoadFloat3(&posSphere);
	XMVECTOR a = XMLoadFloat3(&posA);
	XMVECTOR b = XMLoadFloat3(&posB);

	XMVECTOR closest = ClosestPtPointSegment(p, a, b);
	XMVECTOR diff = p - closest;
	float r = sphere->GetRadius() + capsule->GetRadius();

	return XMVectorGetX(XMVector3Dot(diff, diff)) < r * r;
}

bool CollisionResolver::ResolveCapsuleAndCapsuleCollision(CapsuleCollider* col1, CapsuleCollider* col2)
{
	XMFLOAT3 posA1 = col1->GetPointA();
	XMFLOAT3 posB1 = col1->GetPointB();
	XMFLOAT3 posA2 = col2->GetPointA();
	XMFLOAT3 posB2 = col2->GetPointB();

	XMVECTOR p1 = XMLoadFloat3(&posA1);
	XMVECTOR q1 = XMLoadFloat3(&posB1);
	XMVECTOR p2 = XMLoadFloat3(&posA2);
	XMVECTOR q2 = XMLoadFloat3(&posB2);

	XMVECTOR c1, c2;
	ClosestPtSegmentSegment(p1, q1, p2, q2, c1, c2);

	XMVECTOR diff = c1 - c2;
	float r = col1->GetRadius() + col2->GetRadius();

	return XMVectorGetX(XMVector3Dot(diff, diff)) < r * r;
}
