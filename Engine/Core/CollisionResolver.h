#pragma once
class GameObject;
class SphereCollider;
class CapsuleCollider;

namespace CollisionResolver
{
	bool ResolveCollision(GameObject* obj1, GameObject* obj2);
	bool ResolveCollision(BaseCollider* col1, BaseCollider* col2);
	bool ResolveSphereAndSphereCollision(SphereCollider* col1, SphereCollider* col2);
	bool ResolveSphereAndCapsuleCollision(SphereCollider* sphere, CapsuleCollider* capsule);
	bool ResolveCapsuleAndCapsuleCollision(CapsuleCollider* col1, CapsuleCollider* col2);
};
