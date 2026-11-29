#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Timeline/PlayerStrikeTimeline.h"
#include <cfloat>
#include <cmath>

// Fury: the Rush payoff (D-40, D-41). A fixed string of strikes (jab > cross > hook > leap with the existing clips)
// on a target the Director holds still and with the world slowed while the player keeps 1x (its FuryStarted cue).
//   * each strike is a new attack (BeginAttack), so every one of them can land on the same target
//   * step-in: during a strike's startup it slides so the fist lands at strikeRange on the first active frame,
//     whatever the distance (the target is held: the Fury never whiffs on purpose)
//   * hand-over: the next strike starts at the strike's cancel frame (the clip's own follow-through point), the last
//     strike plays out; then the Task is done and the state's exit row takes it back to Neutral
//   * on exit (done, or cut by a forced state) it posts its end event to the Director, which lets the target go and
//     gives the world its time back
// Its tuning (strikes, ranges, the end event) is data on the Fury state.
namespace
{
	class FuryStrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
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
					if (TaskTuning::Text(s, "clip", strike.clip, problems) & TaskTuning::Text(s, "hitbox", strike.hitbox, problems) &
						TaskTuning::Frames(s, "active", strike.active, problems) & TaskTuning::Int(s, "next", strike.next, problems) &
						TaskTuning::Swing(s, "side", strike.side, problems))
						m_tuning.strikes.push_back(strike);
				}
		}

		// every name the tuning gives (clips, colliders, the end event) is checked here: a typo refuses the actor (Q-13)
		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			bool ok = true;
			if (actor.FindEventDecl(m_tuning.endEvent) < 0)
			{
				problems.push_back("tuning \"endEvent\": \"" + m_tuning.endEvent + "\" is not one of the actor's events");
				ok = false;
			}
			for (size_t i = 0; i < m_tuning.strikes.size(); ++i)
			{
				const std::string where = "strikes[" + std::to_string(i) + "].";
				ok &= TaskTuning::Clip(*m_body, where + "clip", m_tuning.strikes[i].clip, problems);
				ok &= TaskTuning::Collider(*m_body, where + "hitbox", m_tuning.strikes[i].hitbox, problems) != nullptr;
			}
			if (!ok) return;
			for (size_t i = 0; i < m_tuning.strikes.size(); ++i) AddTimeline(i);
		}

		void Enter(TaskContext&) override
		{
			m_memory = Memory{};
			m_memory.active = true;
			if (m_body != nullptr) StartStrike(0);
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr || m_memory.step < 0) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			StepIn();
			const bool last = m_memory.step + 1 >= (int)m_tuning.strikes.size();
			if (!last && (m_memory.handOver || m_body->Playlist()->IsCurrentFinished())) StartStrike(m_memory.step + 1);
		}

		void Exit(TaskContext&) override
		{
			m_memory.active = false;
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
			std::string clip;
			std::string hitbox;        // a collider of the body
			TaskTuning::Window active; // hitbox on, frames@60 of the strike's timeline
			int next = 0;              // frame@60 the next strike takes over (the last strike ignores it: it plays out)
			SwingSide side = SwingSide::Straight; // where the blow comes from: the victim leans / slides the way it carries
		};
		static std::string TimelineName(const Strike& s) { return "fury." + s.clip; }

		void AddTimeline(size_t index) // its names were checked in Bind
		{
			const Strike& s = m_tuning.strikes[index];
			BaseCollider* hitbox = m_body->FindCollider(s.hitbox);
			// the strike timeline's "cancel" window opens at `next`: that is the hand-over. Only while this Task runs, and
			// only for the strike playing now (an old strike's timeline resets its tracks when the next one starts)
			auto handOver = [this, index](const bool& open) { if (m_memory.active && open && m_memory.step == (int)index) m_memory.handOver = true; };
			m_body->Playlist()->AddTimeline(new PlayerStrikeTimeline(m_body->GetAnimator(), s.clip.c_str(), hitbox,
				{ s.active.start, s.active.end, s.next }, handOver), TimelineName(s));
		}

		void StartStrike(int step)
		{
			m_memory.step = step;
			m_memory.handOver = false;
			m_memory.stepFramesLeft = m_tuning.strikes[step].active.start; // lands on the first active frame
			m_body->BeginAttack(m_tuning.attackTag, false, m_tuning.strikes[step].side);
			m_body->Playlist()->Play(TimelineName(m_tuning.strikes[step]), true);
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
			bool active = false;
			int step = -1;          // index into strikes
			bool handOver = false;  // the current strike reached its `next` frame
			int stepFramesLeft = 0;
		} m_memory;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeFuryStrikeTask() { return std::make_unique<FuryStrikeTask>(); }
