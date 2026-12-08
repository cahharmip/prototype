#include "EnemyTask.h"

namespace
{
	class EnemyStrafeTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "left", m_tuning.left, problems);
			ReadTimeline(tuning, "right", m_tuning.right, problems);
			TaskTuning::Num(tuning, "speed", m_tuning.speed, problems);
			TaskTuning::Flag(tuning, "flip", m_tuning.flip, problems);
		}
		void Enter(TaskContext&) override
		{
			const float side = m_enemy->GetAi().PickStrafeSide();
			m_enemy->StartStrafe(side, side > 0.0f ? m_tuning.right : m_tuning.left);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->GetAi().RunCooldown(ctx.deltaTime);
			m_enemy->StrafeStep(ctx.deltaTime, m_tuning.flip ? -m_tuning.speed : m_tuning.speed);
		}

	private:
		struct Tuning
		{
			std::string left;
			std::string right;
			float speed = 0.0f;
			bool flip = false;
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyStrafeTask() { return std::make_unique<EnemyStrafeTask>(); }
