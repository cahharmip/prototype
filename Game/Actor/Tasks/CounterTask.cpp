#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"

// Countering: the bare-fist counter, a stance (sinks into the coil) then the knee released from it, as one of the
// actor's .timeline files (two clips). Around the knee's contact the file turns its hitbox on and this state's armor
// param (its instance data, enter to exit): the hitRule that reads it turns a hit on the body into Absorbed. While
// this state runs its attack counts as a counter (the enemy's counter box takes only those). Ported from the legacy
// Player's Countering + PlayerCounterTimeline.
namespace
{
	class CounterTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Text(tuning, "timeline", m_tuning.file, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Swing(tuning, "side", m_tuning.side, problems);
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			m_timeline = m_timelines.Add(*m_body, actor.id, m_tuning.file, "counter." + m_tuning.file, "timeline", problems);
		}

		void Enter(TaskContext&) override
		{
			if (m_body == nullptr) return;
			m_body->BeginAttack(m_tuning.attackTag, true, m_tuning.side);
			m_timelines.Play(m_timeline, false);
		}
		void Update(TaskContext& ctx) override { if (m_body) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }
		void Exit(TaskContext&) override { if (m_body) m_body->EndCounter(); }
		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		struct Tuning
		{
			std::string attackTag;           // "player.counter"
			std::string file;                // the actor's .timeline: stance + knee, the knee's hitbox and the armor window
			float turnSpeed = 0.0f;          // 1/s
			SwingSide side = SwingSide::Straight; // where the knee comes from: the victim leans / slides the way it carries
		} m_tuning;
		TaskTimelines m_timelines;
		int m_timeline = -1;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeCounterTask() { return std::make_unique<CounterTask>(); }
