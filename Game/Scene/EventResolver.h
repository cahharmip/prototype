#pragma once
#include "../../Engine/Component/HitData.h"
#include <vector>

class Collider;

class EventResolver
{
public:
	static std::vector<HitResult> Resolve(const std::vector<Collider*>& colliders);
};
