#include "TaskTuning.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../Timeline/ClipTimeline.h"

namespace
{
	class HurtTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			TaskTuning::Text(tuning, "clip", m_tuning.clip, problems);
		}
		void Bind(Actor& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body && TaskTuning::Clip(*m_body, "clip", m_tuning.clip, problems)) m_body->GetPlaylist()->AddTimeline(new ClipTimeline(m_body->GetAnimator(), m_tuning.clip.c_str(), false), kTimeline);
		}
		void Enter(TaskContext&) override { if (m_body) m_body->GetPlaylist()->Play(kTimeline); }
		bool Done() const override { return m_body != nullptr && m_body->GetPlaylist()->IsCurrentFinished(); }

	private:
		static constexpr const char* kTimeline = "hurt.reaction";
		struct Tuning { std::string clip; } m_tuning;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeHurtTask() { return std::make_unique<HurtTask>(); }
