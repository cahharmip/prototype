#include "TaskTuning.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Timeline/OneShotTimeline.h"

// Dead: the death clip plays once and holds its last frame. Nothing leaves it (the state is "final" in data).
// Ported from the legacy Player's Dead (onEnter Play("death"), a OneShotTimeline).
namespace
{
	class DeathTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			TaskTuning::Text(tuning, "clip", m_tuning.clip, problems);
		}
		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body && TaskTuning::Clip(*m_body, "clip", m_tuning.clip, problems)) m_body->Playlist()->AddTimeline(new OneShotTimeline(m_body->GetAnimator(), m_tuning.clip.c_str()), kTimeline);
		}
		void Enter(TaskContext&) override { if (m_body) m_body->Playlist()->Play(kTimeline); }

	private:
		static constexpr const char* kTimeline = "death.fall";
		struct Tuning { std::string clip; } m_tuning;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeDeathTask() { return std::make_unique<DeathTask>(); }
