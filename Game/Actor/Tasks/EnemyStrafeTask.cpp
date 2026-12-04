#include "EnemyTask.h"

// Strafing: the cooldown between attacks. Circles the target to a side its controller picks, facing it.
namespace
{
	class EnemyStrafeTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "left", m_tuning.left, problems);
			ReadTimeline(tuning, "right", m_tuning.right, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Strafing);
			const float side = m_enemy->Ai().PickStrafeSide();
			m_enemy->StartStrafe(side, side > 0.0f ? m_tuning.right : m_tuning.left);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->Ai().RunCooldown(ctx.deltaTime);
			m_enemy->StrafeStep(ctx.deltaTime);
		}

	private:
		struct Tuning
		{
			std::string left; // the strafe timeline to its left
			std::string right; // the strafe timeline to its right
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyStrafeTask() { return std::make_unique<EnemyStrafeTask>(); }
