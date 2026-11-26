#include "EventResolver.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/BaseCollider.h"
#include "../../Engine/Core/CollisionResolver.h"

std::vector<HitResult> EventResolver::Resolve(const std::vector<Collider*>& colliders)
{
	std::vector<HitResult> result{};
	if (colliders.empty()) return result;

	for (size_t i = 0; i + 1 < colliders.size(); ++i)
	{
		for (size_t j = i + 1; j < colliders.size(); ++j)
		{
			auto& colGroup1 = colliders[i]->GetAllCollider();
			auto& colGroup2 = colliders[j]->GetAllCollider();
			for (size_t x = 0; x < colGroup1.size(); ++x)
			{
				BaseCollider* col1 = colGroup1[x].get();
				for (size_t y = 0; y < colGroup2.size(); ++y)
				{
					BaseCollider* col2 = colGroup2[y].get();
					if (CollisionResolver::ResolveCollision(col1, col2))
					{
						col1->GetContactTracker().OnCollide(col2);
						col2->GetContactTracker().OnCollide(col1);
					}
				}
			}
		}
	}

	for (Collider* collider : colliders)
		for (auto& subcollider : collider->GetAllCollider())
			subcollider->GetContactTracker().UpdateCollideInfo();

	for (Collider* collider : colliders)
	{
		if (!collider->IsHitNow()) continue;
		result.push_back(collider->ProcessHitInfo());
	}
	return result;
}
