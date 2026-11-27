#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/BaseCollider.h"
#include "../../../Engine/Component/AnimationTimelineTrack.h"
#include "../../../Engine/Component/StateTimelineTrack.h"
#include "../../../Engine/Core/ResourceManager.h"

// Countering: the bare-fist counter, a stance (sinks into the coil) then the knee released from it. Around the
// knee's contact its hitbox is on and so is this state's armor param (D-10 instance data): the hitRule that reads
// it turns a hit on the body into Absorbed. While this state runs its attack counts as a counter (the enemy's
// counter box takes only those). Ported from the legacy Player's Countering + PlayerCounterTimeline.
namespace
{
	class CounterTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			std::string armorParam;
			if (TaskTuning::Text(tuning, "armorParam", armorParam, problems)) m_armor.Bind(schema, instance, armorParam, problems);
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Text(tuning, "stanceClip", m_tuning.stanceClip, problems);
			TaskTuning::Text(tuning, "strikeClip", m_tuning.strikeClip, problems);
			TaskTuning::Text(tuning, "hitbox", m_tuning.hitbox, problems);
			TaskTuning::Frames(tuning, "active", m_tuning.active, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			BaseCollider* hitbox = TaskTuning::Collider(*m_body, "hitbox", m_tuning.hitbox, problems);
			const bool clipsKnown = TaskTuning::Clip(*m_body, "stanceClip", m_tuning.stanceClip, problems) &
				TaskTuning::Clip(*m_body, "strikeClip", m_tuning.strikeClip, problems);
			if (hitbox == nullptr || !clipsKnown) return;
			ResourceManager& rm = ResourceManager::GetInstance();
			const AnimationData& stance = rm.GetAnimationData(m_tuning.stanceClip.c_str());
			const AnimationData& strike = rm.GetAnimationData(m_tuning.strikeClip.c_str());
			const int stanceFrames = (int)stance.duration;
			Timeline* tl = new Timeline(stanceFrames + (int)strike.duration);
			tl->isLooping = false;
			tl->AddTrack(new StateTimelineTrack<bool>(m_tuning.active.start, m_tuning.active.end, true, false,
				[hitbox](const bool& enabled) { hitbox->SetEnable(enabled); }));
			// written only while this state is the current one (see Strike: an old timeline's reset must not leak)
			tl->AddTrack(new StateTimelineTrack<bool>(m_tuning.active.start, m_tuning.active.end, true, false,
				[this](const bool& on) { if (m_active) m_armor.Set(on); }));
			// the stance ends on the exact pose the knee starts from, so the two clips join without a snap
			AnimationTimelineTrack* anim = new AnimationTimelineTrack(m_body->GetAnimator());
			anim->AddClip(&stance, 0);
			anim->AddClip(&strike, stanceFrames);
			tl->AddTrack(anim);
			m_body->Playlist()->AddTimeline(tl, kTimeline);
		}

		void Enter(TaskContext&) override
		{
			m_active = true;
			if (m_body == nullptr) return;
			m_body->BeginAttack(m_tuning.attackTag, true);
			m_body->Playlist()->Play(kTimeline);
		}
		void Update(TaskContext& ctx) override { if (m_body) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }
		void Exit(TaskContext&) override
		{
			m_active = false;
			if (m_body) m_body->EndCounter();
		}
		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		static constexpr const char* kTimeline = "counter.knee";
		struct Tuning
		{
			std::string attackTag;           // "player.counter"
			std::string stanceClip, strikeClip;
			std::string hitbox;              // a collider of the body (the knee)
			TaskTuning::Window active;       // hitbox + armor, frames@60 of the whole counter (contact at 30)
			float turnSpeed = 0.0f;          // 1/s
		} m_tuning;
		Param<bool> m_armor;
		bool m_active = false;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeCounterTask() { return std::make_unique<CounterTask>(); }
