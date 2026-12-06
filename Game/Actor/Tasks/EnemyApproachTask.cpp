#include "EnemyTask.h"

// Approaching: runs at the target; the attack after the run-in is its controller's pick (no roar).
namespace
{
	class EnemyApproachTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
			TaskTuning::Num(tuning, "runSpeed", m_tuning.runSpeed, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Approaching);
			m_enemy->SetPendingAttack(m_enemy->Ai().PickRunInAttack());
			m_enemy->PlayStateTimeline(m_tuning.timeline, false);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->RunTowardTarget(ctx.deltaTime, m_tuning.runSpeed);
		}

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
			float runSpeed = 0.0f; // m/s along its facing, to match its feet
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyApproachTask() { return std::make_unique<EnemyApproachTask>(); }
