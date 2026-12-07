#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/ArenaMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/BlendSpaceTrack.h"
#include "../../../Engine/Core/ResourceManager.h"
#include "../../Timeline/ClipTimeline.h"
#include <cmath>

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
			m_speedSlot = actor.stats.Find(m_tuning.speedAttribute);
			if (m_body == nullptr) return;
			bool ok = m_speedSlot >= 0;
			if (!ok) problems.push_back("tuning \"speedAttribute\": \"" + m_tuning.speedAttribute + "\" is not one of the actor's attributes");
			ok &= TaskTuning::Clip(*m_body, "runClip", m_tuning.runClip, problems);
			for (size_t i = 0; i < m_tuning.strafe.size(); ++i)
				ok &= TaskTuning::Clip(*m_body, "strafe[" + std::to_string(i) + "].clip", m_tuning.strafe[i].clip, problems);
			if (!ok) return;
			TimelinePlaylist* playlist = m_body->Playlist();
			playlist->AddTimeline(new ClipTimeline(m_body->GetAnimator(), m_tuning.runClip.c_str(), true), kRunTimeline);

			BodyMotor* motor = m_body->Motor();
			m_strafeTrack = new BlendSpaceTrack(m_body->GetAnimator(), [motor] { return motor->LocalMoveDir(); });
			m_strafeTrack->SetTargetSpeed(Speed());
			ResourceManager& rm = ResourceManager::GetInstance();
			for (const Sample& s : m_tuning.strafe)
				m_strafeTrack->AddSample(&rm.GetAnimationData(s.clip.c_str()), s.direction, s.speed, s.cycles, s.phase);
			Timeline* strafe = new Timeline(1 << 24);
			strafe->isLooping = true;
			strafe->AddTrack(m_strafeTrack);
			playlist->AddTimeline(strafe, kStrafeTimeline);
		}

		void Enter(TaskContext&) override { PlayGait(); }

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr) return;
			PlayGait();
			BodyMotor* motor = m_body->Motor();
			if (!motor->IsMoveHeld()) return;
			const float speed = Speed();
			m_strafeTrack->SetTargetSpeed(speed);
			const float step = speed * ctx.deltaTime;
			const DirectX::XMFLOAT3 dir = motor->MoveDir();
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			pos.x += dir.x * step;
			pos.z += dir.z * step;
			ArenaMover::Move(m_body, pos);
			if (motor->UseStrafe()) motor->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			else motor->TurnToward(DirectX::XMConvertToDegrees(atan2f(dir.x, dir.z)), ctx.deltaTime, m_tuning.turnSpeed);
		}

	private:
		static constexpr const char* kRunTimeline = "locomotion.run";
		static constexpr const char* kStrafeTimeline = "locomotion.strafe";
		void PlayGait() { if (m_body) m_body->Playlist()->Play(m_body->Motor()->UseStrafe() ? kStrafeTimeline : kRunTimeline); }
		float Speed() const { return m_speedSlot >= 0 ? m_actor->stats.Value(m_speedSlot) : 0.0f; }

		struct Sample
		{
			std::string clip;
			DirectX::XMFLOAT2 direction{};
			float speed = 0.0f;
			int cycles = 1;
			float phase = 0.0f;
		};
		struct Tuning
		{
			float turnSpeed = 0.0f;
			std::string speedAttribute;
			std::string runClip;
			std::vector<Sample> strafe;
		} m_tuning;
		ActorBody* m_body = nullptr;
		ActorRuntime* m_actor = nullptr;
		int m_speedSlot = -1;
		BlendSpaceTrack* m_strafeTrack = nullptr;
	};
}

std::unique_ptr<Task> MakeLocomotionTask() { return std::make_unique<LocomotionTask>(); }
