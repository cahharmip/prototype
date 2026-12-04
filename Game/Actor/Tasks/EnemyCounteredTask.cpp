#include "EnemyTask.h"

// Countered: the counter's knockback once its hold lets go; done when the clip has played.
namespace
{
	class EnemyCounteredTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Countered);
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
		}
		void Exit(TaskContext&) override
		{
			m_enemy->Ai().RestartCooldown();
			m_enemy->ClearCounterRelease();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyCounteredTask() { return std::make_unique<EnemyCounteredTask>(); }
