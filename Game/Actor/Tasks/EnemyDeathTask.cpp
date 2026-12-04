#include "EnemyTask.h"

// Dead: HP 0 in its last phase.
namespace
{
	class EnemyDeathTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Dead);
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
		}

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyDeathTask() { return std::make_unique<EnemyDeathTask>(); }
