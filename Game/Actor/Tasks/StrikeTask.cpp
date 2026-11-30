#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include <cfloat>
#include <cmath>

// Strike: a combo of strikes on one button, used by every state that names it (the light Attacking: jab > cross > hook
// with the leap punch opener; Heavy attacking: its own 2 hits, no leap). Each state has its own tuning and params.
//   * a strike chained from the previous one (this state follows itself) is the combo's next hit, else the first
//   * with a "leap" block: an opener at a target past the first strike's step-in but within the leap range is the
//     leap instead. No block = no leap opener (a far target is a whiff)
//   * each strike is one of the actor's .timeline files: its clip, its hitbox windows, a play-speed window where it
//     plays slower, and the param windows the state's rows read (its cancel window); the leap's file also pulls the
//     body through the flight (a registered motion)
//   * step-in (light motion warping): during the startup it slides so the fist lands at strikeRange on the file's
//     first hitbox frame; never more than stepInMax, and only when locked on or the target is in front (a far target
//     is a whiff, not a teleport)
// Ported from the legacy Player's Attacking, StartStrikeStep, UpdateStrikeStep, WantsLeap, with the same float
// operations.
namespace
{
	class StrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			std::string comboParam;
			if (TaskTuning::Text(tuning, "comboParam", comboParam, problems))
			{
				m_comboStep.Bind(schema, instance, comboParam, problems);
				const int slot = ParamTable::FindIn(schema, comboParam);
				if (slot >= 0 && !schema[slot].keepOnRestart)
					problems.push_back("param \"" + comboParam + "\" (the combo hit) needs \"keepOnRestart\": true, or every hit is the first");
			}
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Num(tuning, "strikeRange", m_tuning.strikeRange, problems);
			TaskTuning::Num(tuning, "stepInMax", m_tuning.stepInMax, problems);
			TaskTuning::Num(tuning, "aimDot", m_tuning.aimDot, problems);
			auto combo = tuning.find("combo");
			if (combo == tuning.end() || !combo->is_array() || combo->empty()) problems.push_back("tuning \"combo\" needs at least one strike");
			else for (const nlohmann::json& s : *combo) { Strike strike; if (ReadStrike(s, strike, problems)) m_tuning.combo.push_back(strike); }
			auto leap = tuning.find("leap");
			m_tuning.hasLeap = leap != tuning.end();
			if (m_tuning.hasLeap && !leap->is_object()) problems.push_back("tuning \"leap\" (the opener from far away) must be an object, or left out for no leap");
			else if (m_tuning.hasLeap)
			{
				ReadStrike(*leap, m_tuning.leap, problems);
				TaskTuning::Num(*leap, "rangeMax", m_tuning.leapRangeMax, problems);
			}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			for (size_t i = 0; i < m_tuning.combo.size(); ++i) AddTimeline(actor, m_tuning.combo[i], "combo[" + std::to_string(i) + "].timeline", problems);
			if (m_tuning.hasLeap) AddTimeline(actor, m_tuning.leap, "leap.timeline", problems);
		}

		void Enter(TaskContext&) override
		{
			if (m_body == nullptr) return;
			// (no snap: the wind-up turns it toward the target, see Update)
			const bool chained = m_actor->behavior.Previous() == m_actor->behavior.Current();
			m_memory.leaping = !chained && WantsLeap();
			if (m_memory.leaping)
			{
				// target far off: leap at it (its file pulls it through the flight). The combo carries on from here
				// with the first strike.
				m_body->BeginAttack(m_tuning.attackTag, false, m_tuning.leap.side);
				m_comboStep.Set(-1);
				m_memory.stepFramesLeft = 0;
				m_timelines.Play(m_tuning.leap.timeline, true);
				return;
			}
			m_comboStep.Set(chained ? (m_comboStep.Get() + 1) % (int)m_tuning.combo.size() : 0);
			const Strike& strike = m_tuning.combo[m_comboStep.Get()];
			m_body->BeginAttack(m_tuning.attackTag, false, strike.side);
			m_timelines.Play(strike.timeline, true);
			StartStrikeStep(m_timelines.Doc(strike.timeline));
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			if (!m_memory.leaping) UpdateStrikeStep();
		}

		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		struct Strike
		{
			std::string file;   // the actor's .timeline it plays
			int timeline = -1;  // index into m_timelines (Bind)
			SwingSide side = SwingSide::Straight; // where the blow comes from: the victim leans / slides the way it carries
		};
		bool ReadStrike(const nlohmann::json& s, Strike& out, std::vector<std::string>& problems)
		{
			return TaskTuning::Text(s, "timeline", out.file, problems) & TaskTuning::Swing(s, "side", out.side, problems);
		}
		// each strike its own timeline in the body's one playlist, named after its file: two strikes (in this state or
		// another Strike state) on one file are refused, give each its own file
		void AddTimeline(ActorRuntime& actor, Strike& s, const std::string& key, std::vector<std::string>& problems)
		{
			s.timeline = m_timelines.Add(*m_body, actor.id, s.file, "strike." + s.file, key, problems);
			if (s.timeline >= 0 && TaskTimelines::FirstHitFrame(m_timelines.Doc(s.timeline)) < 0)
				problems.push_back("tuning \"" + key + "\": \"" + s.file + "\" has no hitbox bar (the step-in lands on its first one)");
		}

		// an opener (not chained) at a target the step-in can't reach, but within leap range. Same aim rule as the step-in
		bool WantsLeap() const
		{
			const BodyMotor* motor = m_body->Motor();
			if (!m_tuning.hasLeap || motor->LockTarget() == nullptr) return false;
			const DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) return false;
			const float yawRad = DirectX::XMConvertToRadians(m_body->transform->GetRotation().y);
			const float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
			const bool aimed = motor->IsLockedOn() || facingDot > m_tuning.aimDot;
			return aimed && distance > m_tuning.strikeRange + m_tuning.stepInMax && distance <= m_tuning.leapRangeMax;
		}

		void StartStrikeStep(const TimelineFile::Doc& doc)
		{
			m_memory.stepFramesLeft = 0;
			const BodyMotor* motor = m_body->Motor();
			if (motor->LockTarget() == nullptr) return;
			const DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) return;
			const float yawRad = DirectX::XMConvertToRadians(m_body->transform->GetRotation().y);
			const float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
			const bool aimed = motor->IsLockedOn() || facingDot > m_tuning.aimDot; // ~45 degrees either side
			if (!aimed || fabsf(distance - m_tuning.strikeRange) > m_tuning.stepInMax) return;
			// ticks until the file's first hitbox frame (a slower play-speed window makes it more ticks): it lands there
			m_memory.stepFramesLeft = TaskTimelines::TicksTo(doc, TaskTimelines::FirstHitFrame(doc));
		}

		void UpdateStrikeStep()
		{
			const BodyMotor* motor = m_body->Motor();
			if (m_memory.stepFramesLeft <= 0 || motor->LockTarget() == nullptr) return;
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) { m_memory.stepFramesLeft = 0; return; }
			// spread what is left of the gap over the frames left, so it lands exactly at the first active frame
			const float step = (distance - m_tuning.strikeRange) / m_memory.stepFramesLeft;
			--m_memory.stepFramesLeft;
			pos.x += dx / distance * step;
			pos.z += dz / distance * step;
			StageMover::Move(m_body, pos);
		}

		struct Tuning
		{
			std::string attackTag;     // what the status resolver and the cue table key on ("player.*")
			float turnSpeed = 0.0f;    // 1/s, faster than walking so a punch still lands on the target
			float strikeRange = 0.0f;  // m centre to centre where the fist lands: just outside the pushbox
			float stepInMax = 0.0f;    // m, the most the step-in moves it
			float aimDot = 0.0f;       // facing . target direction above this = aimed (not locked on)
			std::vector<Strike> combo;
			bool hasLeap = false;      // the tuning has a "leap" block (the opener from far away)
			Strike leap;
			float leapRangeMax = 0.0f; // m, the farthest opener that leaps
		} m_tuning;
		// this visit's memory (enter to exit). Which hit of the combo it is lives in the state's comboParam instead:
		// it must outlive the visit, so it is declared data (keepOnRestart), not Task state (Q-01, D-10)
		struct Memory
		{
			bool leaping = false;
			int stepFramesLeft = 0;
		} m_memory;
		Param<int> m_comboStep; // index into combo, -1 = the leap
		TaskTimelines m_timelines;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeStrikeTask() { return std::make_unique<StrikeTask>(); }
