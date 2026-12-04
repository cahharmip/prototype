#include "EnemyTask.h"

// Hurt: its stagger gauge broke; done when the clip has played (a new break restarts the clip, not the state).
namespace
{
	class EnemyHurtTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Hurt);
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
		}
		void Exit(TaskContext&) override
		{
			m_enemy->Ai().RestartCooldown();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyHurtTask() { return std::make_unique<EnemyHurtTask>(); }
