#include "EnemyTask.h"

// Attacking: the attack its controller picked (after a run-in or a roar); leaving it restarts the cooldown.
namespace
{
	class EnemyAttackTask : public EnemyTask
	{
	public:
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Attacking);
			m_enemy->StartPendingAttack();
		}
		void Exit(TaskContext&) override
		{
			m_enemy->Ai().RestartCooldown();
			m_enemy->EndPendingAttack();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }
	};
}

std::unique_ptr<Task> MakeEnemyAttackTask() { return std::make_unique<EnemyAttackTask>(); }
