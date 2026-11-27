#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/BaseCollider.h"
#include "../../../Engine/Component/AnimationTimelineTrack.h"
#include "../../../Engine/Component/StateTimelineTrack.h"
#include "../../../Engine/Component/InterpolationTimelineTrack.h"
#include "../../../Engine/Core/ResourceManager.h"
#include <cmath>

// Dodging: a hop along the stick (where it points on SCREEN), or with no stick a backstep away from the target.
// Its timeline, all frames@60 from the tuning:
//   startup     the clip runs faster at first (it is the clip's wind-up)
//   hurtboxOff  the body's hurt collider is off (nothing lands)
//   perfectDodgeOn   the perfect-dodge sphere is on: an attack that touches it is a PerfectDodge (the hitRule reads
//                    this state's dodge-window param, D-10 instance data)
//   move        the distance, eased out, moved by the change each frame (the pushbox can stop it at the enemy)
//   cancel      this state's cancel-window param (the rows read it)
// F02: the only dodge clip hops to the character's LEFT; with bodyFacesClip the body turns at the start so its left
// is the dodge direction (the clip reads right for any direction). Ported from the legacy Player's Dodging and the
// generated PlayerDodge timeline (same tracks, same order).
namespace
{
	class DodgeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			std::string cancelParam, windowParam;
			if (TaskTuning::Text(tuning, "cancelParam", cancelParam, problems)) m_cancelWindow.Bind(schema, instance, cancelParam, problems);
			if (TaskTuning::Text(tuning, "dodgeWindowParam", windowParam, problems)) m_dodgeWindow.Bind(schema, instance, windowParam, problems);
			Tuning& t = m_tuning;
			TaskTuning::Text(tuning, "clip", t.clip, problems);
			TaskTuning::Frames(tuning, "clipPart", t.clipPart, problems);
			TaskTuning::Text(tuning, "hurtbox", t.hurtbox, problems);
			TaskTuning::Text(tuning, "perfectDodgeCollider", t.perfectDodgeCollider, problems);
			TaskTuning::Frames(tuning, "startup", t.startup, problems);
			TaskTuning::Num(tuning, "startupSpeed", t.startupSpeed, problems);
			TaskTuning::Frames(tuning, "hurtboxOff", t.hurtboxOff, problems);
			TaskTuning::Frames(tuning, "perfectDodgeOn", t.perfectDodgeOn, problems);
			TaskTuning::Frames(tuning, "dodgeWindow", t.dodgeWindow, problems);
			TaskTuning::Frames(tuning, "move", t.move, problems);
			TaskTuning::Frames(tuning, "cancel", t.cancel, problems);
			TaskTuning::Num(tuning, "distance", t.distance, problems);
			TaskTuning::Flag(tuning, "bodyFacesClip", t.bodyFacesClip, problems);
			TaskTuning::Flag(tuning, "noStickBackstep", t.noStickBackstep, problems);
			TaskTuning::Num(tuning, "turnSpeed", t.turnSpeed, problems);
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			const Tuning& t = m_tuning;
			BaseCollider* hurtbox = TaskTuning::Collider(*m_body, "hurtbox", t.hurtbox, problems);
			BaseCollider* sphere = TaskTuning::Collider(*m_body, "perfectDodgeCollider", t.perfectDodgeCollider, problems);
			const bool clipKnown = TaskTuning::Clip(*m_body, "clip", t.clip, problems);
			if (hurtbox == nullptr || sphere == nullptr || !clipKnown) return;

			Timeline* tl = new Timeline(t.clipPart.end - t.clipPart.start); // as long as the part of the clip it plays
			tl->isLooping = false;
			tl->AddTrack(new StateTimelineTrack<bool>(t.hurtboxOff.start, t.hurtboxOff.end, false, true,
				[hurtbox](const bool& enabled) { hurtbox->SetEnable(enabled); }));
			tl->AddTrack(new StateTimelineTrack<bool>(t.perfectDodgeOn.start, t.perfectDodgeOn.end, true, false,
				[sphere](const bool& enabled) { sphere->SetEnable(enabled); }));
			tl->AddTrack(new StateTimelineTrack<float>(t.startup.start, t.startup.end, t.startupSpeed, 1.0f,
				[tl](const float& speed) { tl->playSpeed = speed; }));
			// the params are written only while this state is the current one (an old timeline resets its tracks when
			// the next state's timeline starts; that must not write into the next state's params)
			tl->AddTrack(new StateTimelineTrack<bool>(t.cancel.start, t.cancel.end, true, false,
				[this](const bool& open) { if (m_active) m_cancelWindow.Set(open); }));
			tl->AddTrack(new StateTimelineTrack<bool>(t.dodgeWindow.start, t.dodgeWindow.end, true, false,
				[this](const bool& open) { if (m_active) m_dodgeWindow.Set(open); }));
			tl->AddTrack(new InterpolationTimelineTrack(t.move.start, t.move.end, [this](float k) { Move(k); }, [] {}));
			AnimationTimelineTrack* anim = new AnimationTimelineTrack(m_body->GetAnimator());
			anim->AddClip(&ResourceManager::GetInstance().GetAnimationData(t.clip.c_str()), 0, t.clipPart.start, t.clipPart.end);
			tl->AddTrack(anim);
			m_body->Playlist()->AddTimeline(tl, kTimeline);
		}

		void Enter(TaskContext&) override
		{
			m_active = true;
			if (m_body == nullptr) return;
			const BodyMotor* motor = m_body->Motor();
			m_memory.eased = 0.0f;
			m_memory.direction = motor->IsMoveHeld() ? motor->MoveDir() : NoStickDirection();
			if (m_tuning.bodyFacesClip)
			{
				// the character's left for yaw y is (cos y, 0, -sin y) (rot.y = 0 faces +Z): solve for y
				DirectX::XMFLOAT3 rot = m_body->transform->GetRotation();
				rot.y = DirectX::XMConvertToDegrees(atan2f(-m_memory.direction.z, m_memory.direction.x));
				m_body->transform->SetRotation(rot);
			}
			m_body->Playlist()->Play(kTimeline, true); // a dodge chained from the cancel window starts over
		}

		void Update(TaskContext& ctx) override
		{
			// facing the clip: hold it (it turns back afterwards)
			if (m_body != nullptr && !m_tuning.bodyFacesClip) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
		}

		void Exit(TaskContext&) override { m_active = false; }
		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		static constexpr const char* kTimeline = "dodge.hop";

		// ease out: fast off the start, slows into the stop. By the change since last frame, not from the start point
		void Move(float k)
		{
			const float eased = 1.0f - (1.0f - k) * (1.0f - k);
			const float step = (eased - m_memory.eased) * m_tuning.distance;
			m_memory.eased = eased;
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			pos.x += m_memory.direction.x * step;
			pos.z += m_memory.direction.z * step;
			m_body->transform->SetPosition(pos);
		}

		DirectX::XMFLOAT3 NoStickDirection() const
		{
			const DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const float yawRad = DirectX::XMConvertToRadians(m_body->transform->GetRotation().y);
			if (!m_tuning.noStickBackstep) return { cosf(yawRad), 0.0f, -sinf(yawRad) }; // the old hop to the left
			// backstep (Souls / DMC): away from the target if there is one, else away from where the body faces
			DirectX::XMFLOAT3 away{ -sinf(yawRad), 0.0f, -cosf(yawRad) };
			if (const GameObject* target = m_body->Motor()->LockTarget())
			{
				const DirectX::XMFLOAT3 t = target->transform->GetPosition();
				const float dx = pos.x - t.x, dz = pos.z - t.z, len = sqrtf(dx * dx + dz * dz);
				if (len > 1e-3f) away = { dx / len, 0.0f, dz / len };
			}
			return away;
		}

		struct Tuning
		{
			std::string clip;
			TaskTuning::Window clipPart;       // the clip frames played; the timeline is this long
			std::string hurtbox, perfectDodgeCollider;
			TaskTuning::Window startup;        // the clip plays at startupSpeed here
			float startupSpeed = 1.0f;
			TaskTuning::Window hurtboxOff, perfectDodgeOn, dodgeWindow, move, cancel;
			float distance = 0.0f;             // m
			bool bodyFacesClip = true;         // F02
			bool noStickBackstep = true;       // F02: off = the old hop to the left
			float turnSpeed = 0.0f;            // 1/s, only when the body does not face the clip
		} m_tuning;
		struct Memory
		{
			DirectX::XMFLOAT3 direction{ 0.0f, 0.0f, 1.0f }; // fixed when the dodge begins
			float eased = 0.0f;                             // how much of the distance is done
		} m_memory;
		Param<bool> m_cancelWindow;
		Param<bool> m_dodgeWindow;
		bool m_active = false;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeDodgeTask() { return std::make_unique<DodgeTask>(); }
