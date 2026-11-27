#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"

// Neutral: stand in a timeline the body already has (its stand clip) and keep facing the lock-on target.
// Ported from the legacy Player's Neutral (onEnter Play("idle"), onUpdate TurnTowardLockTarget).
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
		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body != nullptr && !m_body->Playlist()->Has(m_tuning.timeline))
				problems.push_back("tuning \"timeline\": \"" + m_tuning.timeline + "\" is not a timeline the body has (its stand clip's id)");
		}
		void Enter(TaskContext&) override { if (m_body) m_body->Playlist()->Play(m_tuning.timeline); }
		void Update(TaskContext& ctx) override { if (m_body) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }

	private:
		struct Tuning
		{
			std::string timeline; // a timeline on the body (its stand clip)
			float turnSpeed = 0.0f; // 1/s of the exponential turn toward the target (12 = ~90% in 0.19 s)
		} m_tuning;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeIdleTask() { return std::make_unique<IdleTask>(); }
