#include "EnemyTask.h"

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
			m_enemy->PlayStateTimeline(m_tuning.timeline, false);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->GetAi().RunCooldown(ctx.deltaTime);
		}

	private:
		struct Tuning
		{
			std::string timeline;
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyIdleTask() { return std::make_unique<EnemyIdleTask>(); }
