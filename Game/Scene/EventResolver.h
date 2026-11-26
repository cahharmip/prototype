#pragma once
#include "../../Engine/Component/HitData.h"
#include <vector>

class Collider;

// D-02's Event resolver: this tick's collider contacts -> HitResults. Each victim's hit lambda classifies its own
// hit (pure: dodge window, armor, counter); nothing here writes HP or plays anything (the Status resolver and
// the Director come next). Moved out of DemoScene::Update unchanged.
class EventResolver
{
public:
	static std::vector<HitResult> Resolve(const std::vector<Collider*>& colliders);
};
