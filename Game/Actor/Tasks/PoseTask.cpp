#include "TaskTuning.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/AnimationTimelineTrack.h"
#include "../../../Engine/Component/EventTimelineTrack.h"
#include "../../../Engine/Core/ResourceManager.h"

// Pose: a short held pose that builds up to one moment (the Rage Mode activation; a taunt or a roar later).
// One clip on a timeline `frames` long (a shorter clip holds its last pose), the body keeps facing the lock-on
// target, and at `releaseFrame` the Director is told `releaseEvent` (the burst lands on the release, not on the
// button press). Done when the timeline has run out. Counting the timeline's frames, not seconds, means a hit stop
// on the body (the burst's own freeze) holds the pose too.
// Optional armor, the counter's own mechanism: over the `armor` window the state's bool param `armorParam` is on,
// and the actor's hitRule that reads that param turns a hit on the body into Absorbed. So a pose that must not be
// punished while it plays (the activation) needs no second invulnerability system, only its window in data.
namespace
{
	class PoseTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			TaskTuning::Text(tuning, "clip", m_tuning.clip, problems);
			TaskTuning::Int(tuning, "frames", m_tuning.frames, problems);
			TaskTuning::Int(tuning, "releaseFrame", m_tuning.releaseFrame, problems);
			TaskTuning::Text(tuning, "releaseEvent", m_tuning.releaseEvent, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			if (m_tuning.frames < 1) problems.push_back("tuning \"frames\" must be >= 1");
			if (m_tuning.releaseFrame < 0 || m_tuning.releaseFrame >= m_tuning.frames) problems.push_back("tuning \"releaseFrame\" must be inside the pose (0 .. frames - 1)");
			// both or neither: a window with no param to drive (or the reverse) is a half-written armor, refused
			const bool hasParam = tuning.contains("armorParam"), hasWindow = tuning.contains("armor");
			if (hasParam != hasWindow) problems.push_back("tuning \"armorParam\" and \"armor\" come together (an armored pose names its param and its window)");
			else if (hasParam)
			{
				TaskTuning::BindArmor(tuning, schema, instance, m_armor, problems);
				if (TaskTuning::Frames(tuning, "armor", m_tuning.armor, problems))
				{
					if (m_tuning.armor.start < 0 || m_tuning.armor.end > m_tuning.frames) problems.push_back("tuning \"armor\" must be inside the pose (0 .. frames)");
					// an empty window is armor that never turns on: drop "armorParam" + "armor" instead
					if (m_tuning.armor.end == m_tuning.armor.start) problems.push_back("tuning \"armor\" is empty (end == start): an unarmored pose leaves out armorParam and armor");
				}
				m_hasArmor = true;
			}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (actor.FindEventDecl(m_tuning.releaseEvent) < 0)
				problems.push_back("tuning \"releaseEvent\": \"" + m_tuning.releaseEvent + "\" is not one of the actor's events");
			if (m_body == nullptr || !TaskTuning::Clip(*m_body, "clip", m_tuning.clip, problems)) return;
			Timeline* tl = new Timeline(m_tuning.frames);
			tl->isLooping = false;
			AnimationTimelineTrack* anim = new AnimationTimelineTrack(m_body->GetAnimator());
			anim->AddClip(&ResourceManager::GetInstance().GetAnimationData(m_tuning.clip.c_str()), 0);
			tl->AddTrack(anim);
			tl->AddTrack(new EventTimelineTrack(m_tuning.releaseFrame, m_tuning.releaseFrame + 1, [this] { Release(); }, nullptr));
			if (m_hasArmor)
				tl->AddTrack(TaskTuning::ArmorTrack(m_tuning.armor, m_armor));
			m_timeline = "pose." + m_tuning.clip + "." + m_tuning.releaseEvent; // two Pose states on one body don't share a name
			m_body->Playlist()->AddTimeline(tl, m_timeline);
		}

		void Enter(TaskContext&) override { if (m_body) m_body->Playlist()->Play(m_timeline, true); }
		void Update(TaskContext& ctx) override { if (m_body) m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }
		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		void Release()
		{
			const int decl = m_actor != nullptr ? m_actor->FindEventDecl(m_tuning.releaseEvent) : -1;
			if (decl >= 0 && m_actor->directorInbox != nullptr)
				m_actor->directorInbox->Post(m_actor->eventDecls[decl].Make({ m_actor->body, nullptr, {}, 0.0f }));
		}

		struct Tuning
		{
			std::string clip;
			int frames = 0;           // frames@60 on the body's timeline (a hit stop holds it)
			int releaseFrame = 0;     // the frame the Director is told releaseEvent
			std::string releaseEvent; // an event of the actor's file, posted to the Director
			float turnSpeed = 0.0f;   // 1/s toward the lock-on target
			TaskTuning::Window armor; // frames@60 of the pose the armor param is on (end exclusive)
		} m_tuning;
		bool m_hasArmor = false;
		Param<bool> m_armor;
		std::string m_timeline;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakePoseTask() { return std::make_unique<PoseTask>(); }
