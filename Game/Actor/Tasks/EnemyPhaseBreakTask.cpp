#include "EnemyTask.h"

namespace
{
	class EnemyPhaseBreakTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_actor->SetTarget(nullptr);
			m_enemy->EndFuryFreeze();
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
		}

	private:
		struct Tuning
		{
			std::string timeline;
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyPhaseBreakTask() { return std::make_unique<EnemyPhaseBreakTask>(); }
