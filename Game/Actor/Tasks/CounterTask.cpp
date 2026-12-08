#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../../Engine/Component/TimelinePlaylist.h"

namespace
{
	class CounterTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Text(tuning, "timeline", m_tuning.file, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Swing(tuning, "side", m_tuning.side, problems);
		}

		void Bind(Actor& actor, std::vector<std::string>& problems) override
		{
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			m_timeline = m_timelines.Add(*m_body, actor.GetId(), m_tuning.file, "counter." + m_tuning.file, "timeline", problems);
		}

		void Enter(TaskContext&) override
		{
			if (m_body == nullptr) return;
			m_body->BeginAttack(m_tuning.attackTag, true, m_tuning.side);
			m_timelines.Play(m_timeline, false);
		}
		void Update(TaskContext& ctx) override { if (m_body) m_body->GetMotor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed); }
		void Exit(TaskContext&) override { if (m_body) m_body->EndCounter(); }
		bool Done() const override { return m_body != nullptr && m_body->GetPlaylist()->IsCurrentFinished(); }

	private:
		struct Tuning
		{
			std::string attackTag;
			std::string file;
			float turnSpeed = 0.0f;
			SwingSide side = SwingSide::Straight;
		} m_tuning;
		TaskTimelines m_timelines;
		int m_timeline = -1;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeCounterTask() { return std::make_unique<CounterTask>(); }
