#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/BlendSpaceTrack.h"
#include "../../../Engine/Core/ResourceManager.h"
#include "../../Timeline/ClipTimeline.h"
#include <cmath>

// Moving: run where the stick points (camera relative), at the actor's moveSpeed attribute (effects multiply it,
// D-42). Free: the run clip, facing the way it goes. Locked on: a directional blend space (run / strafe right /
// walk back / strafe left) while it keeps facing the target. Ported from the legacy Player's Moving + MoveAlongInput.
namespace
{
	class LocomotionTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Text(tuning, "speedAttribute", m_tuning.speedAttribute, problems);
			TaskTuning::Text(tuning, "runClip", m_tuning.runClip, problems);
			auto samples = tuning.find("strafe");
			if (samples == tuning.end() || !samples->is_array() || samples->empty())
			{
				problems.push_back("tuning \"strafe\" needs the blend space's samples: [ { clip, direction [right, forward], speed, cycles, phase } ]");
				return;
			}
			for (const nlohmann::json& s : *samples)
			{
				Sample sample;
				bool ok = TaskTuning::Text(s, "clip", sample.clip, problems) & TaskTuning::Num(s, "speed", sample.speed, problems) &
					TaskTuning::Int(s, "cycles", sample.cycles, problems) & TaskTuning::Num(s, "phase", sample.phase, problems);
				auto d = s.find("direction");
				if (d == s.end() || !d->is_array() || d->size() != 2 || !(*d)[0].is_number() || !(*d)[1].is_number())
				{
					problems.push_back("tuning \"strafe\": \"direction\" must be [right, forward]");
					ok = false;
				}
				else sample.direction = { (*d)[0].get<float>(), (*d)[1].get<float>() };
				if (ok) m_tuning.strafe.push_back(sample);
			}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			m_actor = &actor;
			m_speedSlot = actor.attributes.Find(m_tuning.speedAttribute);
			if (m_body == nullptr) return;
			bool ok = m_speedSlot >= 0;
			if (!ok) problems.push_back("tuning \"speedAttribute\": \"" + m_tuning.speedAttribute + "\" is not one of the actor's attributes");
			ok &= TaskTuning::Clip(*m_body, "runClip", m_tuning.runClip, problems);
			for (size_t i = 0; i < m_tuning.strafe.size(); ++i)
				ok &= TaskTuning::Clip(*m_body, "strafe[" + std::to_string(i) + "].clip", m_tuning.strafe[i].clip, problems);
			if (!ok) return;
			TimelinePlaylist* playlist = m_body->Playlist();
			playlist->AddTimeline(new ClipTimeline(m_body->GetAnimator(), m_tuning.runClip.c_str(), true), kRunTimeline);

			// Speed = how fast the clip's foot moves while it is ON the ground; cycles = step cycles in the clip, so they
			// all step together. The body moves at moveSpeed; the steps play at the rate that matches.
			BodyMotor* motor = m_body->Motor();
			m_strafeTrack = new BlendSpaceTrack(m_body->GetAnimator(), [motor] { return motor->LocalMoveDir(); });
			m_strafeTrack->SetTargetSpeed(Speed());
			ResourceManager& rm = ResourceManager::GetInstance();
			for (const Sample& s : m_tuning.strafe)
				m_strafeTrack->AddSample(&rm.GetAnimationData(s.clip.c_str()), s.direction, s.speed, s.cycles, s.phase);
			Timeline* strafe = new Timeline(1 << 24); // a loop with no clip length of its own: the track keeps the phase
			strafe->isLooping = true;
			strafe->AddTrack(m_strafeTrack);
			playlist->AddTimeline(strafe, kStrafeTimeline);
		}

		void Enter(TaskContext&) override { PlayGait(); }

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr) return;
			PlayGait(); // lock on / off while moving: switch (Play does nothing if it's already that one; the change blends)
			BodyMotor* motor = m_body->Motor();
			if (!motor->IsMoveHeld()) return;
			const float speed = Speed();
			m_strafeTrack->SetTargetSpeed(speed); // locked on: the blend space plays its steps at this rate
			const float step = speed * ctx.deltaTime;
			const DirectX::XMFLOAT3 dir = motor->MoveDir();
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			pos.x += dir.x * step;
			pos.z += dir.z * step;
			StageMover::Move(m_body, pos);
			// face where it moves (rot.y = 0 faces local +Z), or the target while locked on: turned toward, not snapped
			if (motor->UseStrafe()) motor->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			else motor->TurnToward(DirectX::XMConvertToDegrees(atan2f(dir.x, dir.z)), ctx.deltaTime, m_tuning.turnSpeed);
		}

	private:
		static constexpr const char* kRunTimeline = "locomotion.run";
		static constexpr const char* kStrafeTimeline = "locomotion.strafe";
		void PlayGait() { if (m_body) m_body->Playlist()->Play(m_body->Motor()->UseStrafe() ? kStrafeTimeline : kRunTimeline); }
		float Speed() const { return m_speedSlot >= 0 ? m_actor->attributes.Value(m_speedSlot) : 0.0f; }

		struct Sample
		{
			std::string clip;
			DirectX::XMFLOAT2 direction{}; // where the clip moves the body, its own frame (right, forward)
			float speed = 0.0f;           // m/s of its steps on the ground
			int cycles = 1;               // step cycles in the clip
			float phase = 0.0f;           // 0..1 of a cycle
		};
		struct Tuning
		{
			float turnSpeed = 0.0f;     // 1/s of the exponential turn
			std::string speedAttribute; // m/s, an attribute so effects can change it (Rush, D-42)
			std::string runClip;        // free (not locked on) run, looped
			std::vector<Sample> strafe; // the locked-on blend space
		} m_tuning;
		ActorBody* m_body = nullptr;
		ActorRuntime* m_actor = nullptr;
		int m_speedSlot = -1;
		BlendSpaceTrack* m_strafeTrack = nullptr; // owned by its timeline
	};
}

std::unique_ptr<Task> MakeLocomotionTask() { return std::make_unique<LocomotionTask>(); }
