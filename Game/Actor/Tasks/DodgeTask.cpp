#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/StageMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/BaseCollider.h"
#include "../../../Engine/Component/AnimationTimelineTrack.h"
#include "../../../Engine/Component/StateTimelineTrack.h"
#include "../../../Engine/Component/InterpolationTimelineTrack.h"
#include "../../../Engine/Core/ResourceManager.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// Dodging: a hop along the stick (where it points on SCREEN), or with no stick a backstep away from the target.
// Its timeline, all frames@60 from the tuning:
//   startup     the clip runs faster at first (it is the clip's wind-up)
//   hurtboxOff  the body's hurt collider is off (nothing lands)
//   perfectDodgeOn   the perfect-dodge sphere is on: an attack that touches it is a PerfectDodge (the hitRule reads
//                    this state's dodge-window param, D-10 instance data)
//   move        the distance, eased out, moved by the change each frame (the pushbox can stop it at the enemy)
//   cancel      this state's cancel-window param (the rows read it)
// Optional "fasterWithStacks": { "effect", "hurtboxOffStart": [one start per stack, 1 stack first] }: with that
// effect on, the hurtbox goes off sooner (the rest of the dodge, the perfect-dodge window included, is unchanged).
// One timeline per stack count is built up front; the dodge picks the one for the stacks it starts with.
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
			if (auto f = tuning.find("fasterWithStacks"); f != tuning.end())
			{
				if (!f->is_object()) { problems.push_back("tuning \"fasterWithStacks\" must be an object { effect, hurtboxOffStart: [...] }"); return; }
				TaskTuning::Text(*f, "effect", t.stackEffect, problems);
				auto starts = f->find("hurtboxOffStart");
				if (starts == f->end() || !starts->is_array() || starts->empty())
					problems.push_back("tuning \"fasterWithStacks.hurtboxOffStart\" must list a start frame per stack (1 stack first)");
				else
					for (size_t i = 0; i < starts->size(); ++i)
					{
						const nlohmann::json& v = (*starts)[i];
						if (!v.is_number_integer()) { problems.push_back("tuning \"fasterWithStacks.hurtboxOffStart\" holds whole frames"); break; }
						const int start = v.get<int>();
						// earlier than (or the same as) no stacks, and still a real window
						if (start < 0 || start > t.hurtboxOff.start)
							problems.push_back("tuning \"fasterWithStacks.hurtboxOffStart[" + std::to_string(i) + "]\" must be 0 .. hurtboxOff.start (" + std::to_string(t.hurtboxOff.start) + ")");
						t.hurtboxOffStartPerStack.push_back(start);
					}
			}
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
			if (!t.stackEffect.empty())
			{
				m_stackEffect = actor.effects.Find(t.stackEffect);
				if (m_stackEffect < 0) problems.push_back("tuning \"fasterWithStacks.effect\": \"" + t.stackEffect + "\" is not one of the actor's effects");
			}
			AddTimeline(hurtbox, sphere, t.hurtboxOff.start, kTimeline);
			for (size_t i = 0; i < t.hurtboxOffStartPerStack.size(); ++i)
				AddTimeline(hurtbox, sphere, t.hurtboxOffStartPerStack[i], std::string(kTimeline) + ".stacks" + std::to_string(i + 1));
		}

		// the whole hop; only where the hurtbox goes off differs between the stack counts
		void AddTimeline(BaseCollider* hurtbox, BaseCollider* sphere, int hurtboxOffStart, const std::string& name)
		{
			const Tuning& t = m_tuning;

			Timeline* tl = new Timeline(t.clipPart.end - t.clipPart.start); // as long as the part of the clip it plays
			tl->isLooping = false;
			tl->AddTrack(new StateTimelineTrack<bool>(hurtboxOffStart, t.hurtboxOff.end, false, true,
				[hurtbox](const bool& enabled) { hurtbox->SetEnable(enabled); }));
			tl->AddTrack(new StateTimelineTrack<bool>(t.perfectDodgeOn.start, t.perfectDodgeOn.end, true, false,
				[sphere](const bool& enabled) { sphere->SetEnable(enabled); }));
			tl->AddTrack(new StateTimelineTrack<float>(t.startup.start, t.startup.end, t.startupSpeed, 1.0f,
				[tl](const float& speed) { tl->playSpeed = speed; }));
			tl->AddTrack(new StateTimelineTrack<bool>(t.cancel.start, t.cancel.end, true, false,
				[this](const bool& open) { m_cancelWindow.Set(open); }));
			tl->AddTrack(new StateTimelineTrack<bool>(t.dodgeWindow.start, t.dodgeWindow.end, true, false,
				[this](const bool& open) { m_dodgeWindow.Set(open); }));
			tl->AddTrack(new InterpolationTimelineTrack(t.move.start, t.move.end, [this](float k) { Move(k); }, [] {}));
			AnimationTimelineTrack* anim = new AnimationTimelineTrack(m_body->GetAnimator());
			anim->AddClip(&ResourceManager::GetInstance().GetAnimationData(t.clip.c_str()), 0, t.clipPart.start, t.clipPart.end);
			tl->AddTrack(anim);
			m_body->Playlist()->AddTimeline(tl, name);
		}

		void Enter(TaskContext& ctx) override
		{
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
			// the stacks it starts with pick how soon the hurtbox goes off (more stacks than listed = the last one)
			const int stacks = m_stackEffect >= 0 ? ctx.actor.effects.Stacks(m_stackEffect) : 0;
			const int level = (std::min)(stacks, (int)m_tuning.hurtboxOffStartPerStack.size());
			const std::string name = level == 0 ? std::string(kTimeline) : std::string(kTimeline) + ".stacks" + std::to_string(level);
			m_body->Playlist()->Play(name, true); // a dodge chained from the cancel window starts over
			if (level > 0) Debug::Log(L"Dodge: hurtbox off from frame " + std::to_wstring(m_tuning.hurtboxOffStartPerStack[level - 1]) +
				L" (" + std::to_wstring(stacks) + L" stacks)\n");
		}

		void Update(TaskContext& ctx) override
		{
			// facing the clip: hold it (it turns back afterwards)
			if (m_body != nullptr && !m_tuning.bodyFacesClip) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
		}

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
			StageMover::Move(m_body, pos);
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
			std::string stackEffect;           // "" = no faster dodge with stacks
			std::vector<int> hurtboxOffStartPerStack; // [0] = 1 stack, [1] = 2 stacks, ...
		} m_tuning;
		int m_stackEffect = -1;
		struct Memory
		{
			DirectX::XMFLOAT3 direction{ 0.0f, 0.0f, 1.0f }; // fixed when the dodge begins
			float eased = 0.0f;                             // how much of the distance is done
		} m_memory;
		Param<bool> m_cancelWindow;
		Param<bool> m_dodgeWindow;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeDodgeTask() { return std::make_unique<DodgeTask>(); }
