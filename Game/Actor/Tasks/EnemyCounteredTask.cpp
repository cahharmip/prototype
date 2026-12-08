#include "EnemyTask.h"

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
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
		}
		void Exit(TaskContext&) override
		{
			m_enemy->GetAi().RestartCooldown();
			m_enemy->ClearCounterRelease();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }

	private:
		struct Tuning
		{
			std::string timeline;
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyCounteredTask() { return std::make_unique<EnemyCounteredTask>(); }
