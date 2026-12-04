#include "EnemyTask.h"

// Idle: before the fight has a target (and after the player is down). Its cooldown runs.
namespace
{
	class EnemyIdleTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Idle);
			m_enemy->PlayStateTimeline(m_tuning.timeline, false);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->Ai().RunCooldown(ctx.deltaTime);
		}

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyIdleTask() { return std::make_unique<EnemyIdleTask>(); }
