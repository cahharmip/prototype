#pragma once
#include "../../Engine/Component/Component.h"

// Where the enemy's behavior gets its step: a component in the place its old C++ state machine had (after the
// animator, before the timelines), so it runs with the time the enemy gives its components (none while a Fury holds it).
class EnemyBehaviorDriver : public Component
{
public:
	void Update(float deltaTime) override;
};
