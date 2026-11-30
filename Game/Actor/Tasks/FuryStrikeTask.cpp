#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include <cfloat>
#include <cmath>

// Fury: the Rush payoff (D-40, D-41). A fixed string of strikes (jab > cross > hook > leap with the existing clips)
// on a target the Director holds still and with the world slowed while the player keeps 1x (its FuryStarted cue).
//   * each strike is one of the actor's .timeline files (its clip, its hitbox windows) and a new attack
//     (BeginAttack), so every one of them can land on the same target
//   * step-in: during a strike's startup it slides so the fist lands at strikeRange on the file's first hitbox
//     frame, whatever the distance (the target is held: the Fury never whiffs on purpose)
//   * hand-over: the next strike starts once the strike's file turns the state's hand-over param on (the clip's own
//     follow-through point), the last strike plays out; then the Task is done and the state's exit row takes it
//     back to Neutral
//   * on exit (done, or cut by a forced state) it posts its end event to the Director, which lets the target go and
//     gives the world its time back
// Its tuning (strikes, ranges, the end event, the hand-over param) is data on the Fury state.
namespace
{
	class FuryStrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			std::string handOver;
			if (TaskTuning::Text(tuning, "handOverParam", handOver, problems)) m_handOver.Bind(schema, instance, handOver, problems);
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Text(tuning, "endEvent", m_tuning.endEvent, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Num(tuning, "strikeRange", m_tuning.strikeRange, problems);
			auto strikes = tuning.find("strikes");
			if (strikes == tuning.end() || !strikes->is_array() || strikes->empty()) problems.push_back("tuning \"strikes\" needs at least one strike");
			else
				for (const nlohmann::json& s : *strikes)
				{
					Strike strike;
					if (TaskTuning::Text(s, "timeline", strike.file, problems) & TaskTuning::Swing(s, "side", strike.side, problems))
						m_tuning.strikes.push_back(strike);
				}
		}

		// every name the tuning gives (its files and what they name, the end event) is checked here: a typo refuses
		// the actor at load, never a lookup that fails mid-fight
		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			if (actor.FindEventDecl(m_tuning.endEvent) < 0)
				problems.push_back("tuning \"endEvent\": \"" + m_tuning.endEvent + "\" is not one of the actor's events");
			for (size_t i = 0; i < m_tuning.strikes.size(); ++i)
			{
				Strike& s = m_tuning.strikes[i];
				const std::string key = "strikes[" + std::to_string(i) + "].timeline";
				// each strike its own timeline in the body's one playlist, named after its file
				s.timeline = m_timelines.Add(*m_body, actor.id, s.file, "fury." + s.file, key, problems);
				if (s.timeline >= 0 && TaskTimelines::FirstHitFrame(m_timelines.Doc(s.timeline)) < 0)
					problems.push_back("tuning \"" + key + "\": \"" + s.file + "\" has no hitbox bar (the step-in lands on its first one)");
			}
		}

		void Enter(TaskContext&) override
		{
			m_memory = Memory{};
			if (m_body != nullptr) StartStrike(0);
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr || m_memory.step < 0) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			StepIn();
			const bool last = m_memory.step + 1 >= (int)m_tuning.strikes.size();
			if (!last && (m_handOver.Get() || m_body->Playlist()->IsCurrentFinished())) StartStrike(m_memory.step + 1);
		}

		void Exit(TaskContext&) override
		{
			const int decl = m_actor != nullptr ? m_actor->FindEventDecl(m_tuning.endEvent) : -1;
			if (decl >= 0 && m_actor->directorInbox != nullptr)
				m_actor->directorInbox->Post(m_actor->eventDecls[decl].Make({ m_actor->body, nullptr, {}, 0.0f }));
		}

		bool Done() const override
		{
			return m_body != nullptr && m_memory.step + 1 >= (int)m_tuning.strikes.size() && m_body->Playlist()->IsCurrentFinished();
		}

	private:
		struct Strike
		{
			std::string file;   // the actor's .timeline it plays; the next strike takes over where its file turns the
			                    // hand-over param on (the last strike ignores it: it plays out)
			int timeline = -1;  // index into m_timelines (Bind)
			SwingSide side = SwingSide::Straight; // where the blow comes from: the victim leans / slides the way it carries
		};

		void StartStrike(int step)
		{
			m_memory.step = step;
			const Strike& strike = m_tuning.strikes[step];
			m_body->BeginAttack(m_tuning.attackTag, false, strike.side);
			// the strike it follows is left here: that file's tracks reset, so its hand-over window is off again
			m_timelines.Play(strike.timeline, true);
			const TimelineFile::Doc& doc = m_timelines.Doc(strike.timeline);
			m_memory.stepFramesLeft = TaskTimelines::TicksTo(doc, TaskTimelines::FirstHitFrame(doc)); // lands on the first hitbox frame
		}

		// spread what is left of the gap over the startup frames left, so the fist lands at strikeRange
		void StepIn()
		{
			const BodyMotor* motor = m_body->Motor();
			if (m_memory.stepFramesLeft <= 0 || motor->LockTarget() == nullptr) return;
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) { m_memory.stepFramesLeft = 0; return; }
			const float step = (distance - m_tuning.strikeRange) / m_memory.stepFramesLeft;
			--m_memory.stepFramesLeft;
			pos.x += dx / distance * step;
			pos.z += dz / distance * step;
			StageMover::Move(m_body, pos);
		}

		struct Tuning
		{
			std::string attackTag;    // what the status resolver and the cue table key on ("player.*")
			std::string endEvent;     // posted to the Director on exit: the hold and the slowed world end
			float turnSpeed = 0.0f;   // 1/s, it keeps facing the held target between strikes
			float strikeRange = 0.0f; // m centre to centre where each fist lands
			std::vector<Strike> strikes;
		} m_tuning;
		// one Fury's memory: built on Enter, it lives until Exit
		struct Memory
		{
			int step = -1;          // index into strikes
			int stepFramesLeft = 0;
		} m_memory;
		Param<bool> m_handOver; // the strike playing now reached its follow-through: the next one may start
		TaskTimelines m_timelines;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeFuryStrikeTask() { return std::make_unique<FuryStrikeTask>(); }
