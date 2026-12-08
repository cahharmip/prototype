#include "EnemyTask.h"

namespace
{
	class EnemyAttackTask : public EnemyTask
	{
	public:
		void Enter(TaskContext&) override
		{
			m_enemy->StartPendingAttack();
		}
		void Exit(TaskContext&) override
		{
			m_actor->GetAi().RestartCooldown();
			m_enemy->EndPendingAttack();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }
	};
}

std::unique_ptr<Task> MakeEnemyAttackTask() { return std::make_unique<EnemyAttackTask>(); }
