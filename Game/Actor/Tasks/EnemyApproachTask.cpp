#include "EnemyTask.h"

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
			m_enemy->SetPendingAttack(m_enemy->GetAi().PickRunInAttack());
			m_enemy->PlayStateTimeline(m_tuning.timeline, false);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->RunTowardTarget(ctx.deltaTime, m_tuning.runSpeed);
		}

	private:
		struct Tuning
		{
			std::string timeline;
			float runSpeed = 0.0f;
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyApproachTask() { return std::make_unique<EnemyApproachTask>(); }
