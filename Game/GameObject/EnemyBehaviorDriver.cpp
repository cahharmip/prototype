#include "EnemyBehaviorDriver.h"
#include "Enemy.h"

void EnemyBehaviorDriver::Update(float deltaTime)
{
	if (Enemy* enemy = dynamic_cast<Enemy*>(owner)) enemy->TickBehavior(deltaTime);
}
