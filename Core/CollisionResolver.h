#pragma once
class GameObject;
class SphereCollider;

namespace CollisionResolver
{
	bool ResolveCollision(GameObject* obj1, GameObject* obj2);
	bool ResolveSphereAndSphereCollision(SphereCollider* col1, SphereCollider* col2);
};