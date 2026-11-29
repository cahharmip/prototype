#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Timeline/PlayerStrikeTimeline.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

// Strike: a combo of strikes on one button, used by every state that names it (the light Attacking: jab > cross > hook
// with the leap punch opener; Heavy attacking: its own 2 hits, no leap). Each state has its own tuning and params.
//   * a strike chained from the previous one (this state follows itself) is the combo's next hit, else the first
//   * with a "leap" block: an opener at a target past the first strike's step-in but within the leap range is the
//     leap instead. No block = no leap opener (a far target is a whiff)
//   * each strike plays at its own playSpeed (timeline frames per tick); its active / cancelFrom frames are frames of
//     the clip, so at 0.75 they come 1/0.75 times later in ticks (frames@60 only at 1)
//   * step-in (light motion warping): during the startup it slides so the fist lands at strikeRange; never more
//     than stepInMax, and only when locked on or the target is in front (a far target is a whiff, not a teleport)
//   * leap pull: during the clip's flight it covers the share of what is LEFT of the gap the flight curve covers,
//     re-measured every frame, so it lands at strikeRange on the contact frame even if the target moves
// The cancel window is this state's param (D-10 instance data, D-54), written by each strike's timeline; the
// state's rows read it. Ported from the legacy Player's Attacking, StartStrikeStep, UpdateStrikeStep, WantsLeap,
// UpdateLeapPull, with the same float operations.
namespace
{
	class StrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			std::string cancelParam;
			if (TaskTuning::Text(tuning, "cancelParam", cancelParam, problems)) m_cancelWindow.Bind(schema, instance, cancelParam, problems);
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
				TaskTuning::Frames(*leap, "flight", m_tuning.leapFlight, problems);
				TaskTuning::Num(*leap, "rangeMax", m_tuning.leapRangeMax, problems);
			}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			bool ok = true;
			for (size_t i = 0; i < m_tuning.combo.size(); ++i) ok &= KnowsNames(m_tuning.combo[i], "combo[" + std::to_string(i) + "].", problems);
			if (m_tuning.hasLeap) ok &= KnowsNames(m_tuning.leap, "leap.", problems);
			if (!ok) return;
			for (size_t i = 0; i < m_tuning.combo.size(); ++i) AddTimeline(m_tuning.combo[i], "combo[" + std::to_string(i) + "].", problems);
			if (m_tuning.hasLeap) AddTimeline(m_tuning.leap, "leap.", problems);
		}

		void Enter(TaskContext&) override
		{
			if (m_body == nullptr) return;
			// (no snap: the wind-up turns it toward the target, see Update)
			const bool chained = m_actor->behavior.Previous() == m_actor->behavior.Current();
			m_memory.leaping = !chained && WantsLeap();
			if (m_memory.leaping)
			{
				// target far off: leap at it. The combo carries on from here with the first strike.
				m_body->BeginAttack(m_tuning.attackTag, false, m_tuning.leap.side);
				m_comboStep.Set(-1);
				m_memory.leapEased = 0.0f;
				m_memory.stepFramesLeft = 0;
				m_body->Playlist()->Play(TimelineName(m_tuning.leap), true);
				return;
			}
			m_comboStep.Set(chained ? (m_comboStep.Get() + 1) % (int)m_tuning.combo.size() : 0);
			m_body->BeginAttack(m_tuning.attackTag, false, m_tuning.combo[m_comboStep.Get()].side);
			m_body->Playlist()->Play(TimelineName(m_tuning.combo[m_comboStep.Get()]), true);
			StartStrikeStep();
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			if (m_memory.leaping) UpdateLeapPull();
			else UpdateStrikeStep();
		}

		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		struct Strike
		{
			std::string clip;
			std::string hitbox;          // a collider of the body
			TaskTuning::Window active;   // hitbox on, clip frames (= frames@60 at playSpeed 1)
			int cancelFrom = 0;          // clip frame: the cancel window is open from here to the end
			float playSpeed = 0.0f;      // timeline frames per tick at time scale 1 (1 = as authored, < 1 = slower)
			SwingSide side = SwingSide::Straight; // where the blow comes from: the victim leans / slides the way it carries
		};
		bool ReadStrike(const nlohmann::json& s, Strike& out, std::vector<std::string>& problems)
		{
			const bool ok = TaskTuning::Text(s, "clip", out.clip, problems) & TaskTuning::Text(s, "hitbox", out.hitbox, problems) &
				TaskTuning::Frames(s, "active", out.active, problems) & TaskTuning::Int(s, "cancelFrom", out.cancelFrom, problems) &
				TaskTuning::Num(s, "playSpeed", out.playSpeed, problems) & TaskTuning::Swing(s, "side", out.side, problems);
			if (ok && out.playSpeed <= 0.0f) { problems.push_back("tuning \"playSpeed\" must be above 0 (0 never reaches the hit)"); return false; }
			return ok;
		}
		bool KnowsNames(const Strike& s, const std::string& where, std::vector<std::string>& problems) const
		{
			return TaskTuning::Clip(*m_body, where + "clip", s.clip, problems) &
				(TaskTuning::Collider(*m_body, where + "hitbox", s.hitbox, problems) != nullptr);
		}
		static std::string TimelineName(const Strike& s) { return "strike." + s.clip; }
		// its names were checked in Bind. The timeline is named by its clip in the body's one playlist, so two strikes
		// (in this state or another Strike state) on one clip id would share a timeline: refused, give each its own clip id
		void AddTimeline(const Strike& s, const std::string& where, std::vector<std::string>& problems)
		{
			if (m_body->Playlist()->Has(TimelineName(s)))
			{
				problems.push_back("tuning \"" + where + "clip\": \"" + s.clip + "\" is already used by another strike; give this one its own clip id in body.clips");
				return;
			}
			BaseCollider* hitbox = m_body->FindCollider(s.hitbox);
			auto cancelWindow = [this](const bool& open) { m_cancelWindow.Set(open); };
			auto* timeline = new PlayerStrikeTimeline(m_body->GetAnimator(), s.clip.c_str(), hitbox,
				{ s.active.start, s.active.end, s.cancelFrom }, cancelWindow);
			timeline->playSpeed = s.playSpeed;
			m_body->Playlist()->AddTimeline(timeline, TimelineName(s));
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

		void StartStrikeStep()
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
			// ticks until the first active frame (it is a clip frame, reached at playSpeed frames per tick): it lands there
			const Strike& strike = m_tuning.combo[m_comboStep.Get()];
			m_memory.stepFramesLeft = (int)ceilf((float)strike.active.start / strike.playSpeed);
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

		void UpdateLeapPull()
		{
			const BodyMotor* motor = m_body->Motor();
			if (motor->LockTarget() == nullptr) return;
			const float kFlightStart = (float)m_tuning.leapFlight.start, kFlightEnd = (float)m_tuning.leapFlight.end;
			const float frame = m_body->Playlist()->CurrentFrame();
			const float t = std::clamp((frame - kFlightStart) / (kFlightEnd - kFlightStart), 0.0f, 1.0f);
			const float eased = t * t * (3.0f - 2.0f * t); // the clip's root travel was authored on a smoothstep
			if (eased <= m_memory.leapEased) return; // windup, hit stop, or already landed
			const float share = m_memory.leapEased >= 1.0f ? 1.0f : (eased - m_memory.leapEased) / (1.0f - m_memory.leapEased);
			m_memory.leapEased = eased;
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) return;
			const float step = (std::max)(0.0f, distance - m_tuning.strikeRange) * share; // never pulls it backward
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
			TaskTuning::Window leapFlight; // frames of the clip's flight (the pull runs here)
			float leapRangeMax = 0.0f;     // m, the farthest opener that leaps
		} m_tuning;
		// this visit's memory (enter to exit). Which hit of the combo it is lives in the state's comboParam instead:
		// it must outlive the visit, so it is declared data (keepOnRestart), not Task state (Q-01, D-10)
		struct Memory
		{
			bool leaping = false;
			int stepFramesLeft = 0;
			float leapEased = 0.0f;  // how much of the flight is done (0..1), last frame
		} m_memory;
		Param<bool> m_cancelWindow;
		Param<int> m_comboStep; // index into combo, -1 = the leap
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeStrikeTask() { return std::make_unique<StrikeTask>(); }
