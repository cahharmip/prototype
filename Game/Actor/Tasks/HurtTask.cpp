#include "TaskTuning.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Timeline/ClipTimeline.h"

// Hurt: the hit reaction plays once; the Task is done when it has played (the state's exit row goes back to the
// fallback). The rows that bring it in (a Damaged verdict) and clear the input buffer are data.
// Ported from the legacy Player's Hurt (onEnter Play("hurt"), -> Neutral when the timeline finished).
namespace
{
	class HurtTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			TaskTuning::Text(tuning, "clip", m_tuning.clip, problems);
		}
		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body && TaskTuning::Clip(*m_body, "clip", m_tuning.clip, problems)) m_body->Playlist()->AddTimeline(new ClipTimeline(m_body->GetAnimator(), m_tuning.clip.c_str(), false), kTimeline);
		}
		void Enter(TaskContext&) override { if (m_body) m_body->Playlist()->Play(kTimeline); }
		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		static constexpr const char* kTimeline = "hurt.reaction";
		struct Tuning { std::string clip; } m_tuning; // played once, then it holds the last frame
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeHurtTask() { return std::make_unique<HurtTask>(); }
