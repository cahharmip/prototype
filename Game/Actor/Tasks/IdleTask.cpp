#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"

namespace
{
	class IdleTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			TaskTuning::Text(tuning, "timeline", m_tuning.timeline, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
		}
		void Bind(Actor& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body != nullptr && !m_body->GetPlaylist()->Has(m_tuning.timeline))
				problems.push_back("tuning \"timeline\": \"" + m_tuning.timeline + "\" is not a timeline the body has (its stand clip's id)");
		}
		void Enter(TaskContext&) override { if (m_body) m_body->GetPlaylist()->Play(m_tuning.timeline); }
		void Update(TaskContext& ctx) override { if (m_body) m_body->GetMotor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }

	private:
		struct Tuning
		{
			std::string timeline;
			float turnSpeed = 0.0f;
		} m_tuning;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeIdleTask() { return std::make_unique<IdleTask>(); }
