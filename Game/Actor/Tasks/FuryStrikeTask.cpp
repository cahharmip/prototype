#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/ArenaMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include <cfloat>
#include <cmath>

namespace
{
	class FuryStrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			std::string handOver;
			if (TaskTuning::Text(tuning, "handOverParam", handOver, problems)) m_handOver.Bind(schema, instance, handOver, problems);
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Text(tuning, "endSignal", m_tuning.endSignal, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Num(tuning, "strikeRange", m_tuning.strikeRange, problems);
			auto strikes = tuning.find("strikes");
			if (strikes == tuning.end() || !strikes->is_array() || strikes->empty()) problems.push_back("tuning \"strikes\" needs at least one strike");
			else
				for (const nlohmann::json& s : *strikes)
				{
					Strike strike;
					if (TaskTuning::Text(s, "timeline", strike.file, problems) & TaskTuning::Swing(s, "side", strike.side, problems))
						m_tuning.strikes.push_back(strike);
				}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			if (actor.FindSignalDecl(m_tuning.endSignal) < 0)
				problems.push_back("tuning \"endSignal\": \"" + m_tuning.endSignal + "\" is not one of the actor's signals");
			for (size_t i = 0; i < m_tuning.strikes.size(); ++i)
			{
				Strike& s = m_tuning.strikes[i];
				const std::string key = "strikes[" + std::to_string(i) + "].timeline";
				s.timeline = m_timelines.Add(*m_body, actor.id, s.file, "fury." + s.file, key, problems);
				if (s.timeline >= 0 && TaskTimelines::FirstHitFrame(m_timelines.Doc(s.timeline)) < 0)
					problems.push_back("tuning \"" + key + "\": \"" + s.file + "\" has no hitbox bar (the step-in lands on its first one)");
			}
		}

		void Enter(TaskContext&) override
		{
			m_memory = Memory{};
			if (m_body != nullptr) StartStrike(0);
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr || m_memory.step < 0) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			StepIn();
			const bool last = m_memory.step + 1 >= (int)m_tuning.strikes.size();
			if (!last && (m_handOver.Get() || m_body->Playlist()->IsCurrentFinished())) StartStrike(m_memory.step + 1);
		}

		void Exit(TaskContext&) override
		{
			const int decl = m_actor != nullptr ? m_actor->FindSignalDecl(m_tuning.endSignal) : -1;
			if (decl >= 0 && m_actor->directorInbox != nullptr)
				m_actor->directorInbox->Post(m_actor->signalDecls[decl].Make({ m_actor->body, nullptr, {}, 0.0f }));
		}

		bool Done() const override
		{
			return m_body != nullptr && m_memory.step + 1 >= (int)m_tuning.strikes.size() && m_body->Playlist()->IsCurrentFinished();
		}

	private:
		struct Strike
		{
			std::string file;
			int timeline = -1;
			SwingSide side = SwingSide::Straight;
		};

		void StartStrike(int step)
		{
			m_memory.step = step;
			const Strike& strike = m_tuning.strikes[step];
			m_body->BeginAttack(m_tuning.attackTag, false, strike.side);
			m_timelines.Play(strike.timeline, true);
			const TimelineFile::Doc& doc = m_timelines.Doc(strike.timeline);
			m_memory.stepFramesLeft = TaskTimelines::TicksTo(doc, TaskTimelines::FirstHitFrame(doc));
		}

		void StepIn()
		{
			const BodyMotor* motor = m_body->Motor();
			if (m_memory.stepFramesLeft <= 0 || motor->LockTarget() == nullptr) return;
			DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) { m_memory.stepFramesLeft = 0; return; }
			const float step = (distance - m_tuning.strikeRange) / m_memory.stepFramesLeft;
			--m_memory.stepFramesLeft;
			pos.x += dx / distance * step;
			pos.z += dz / distance * step;
			ArenaMover::Move(m_body, pos);
		}

		struct Tuning
		{
			std::string attackTag;
			std::string endSignal;
			float turnSpeed = 0.0f;
			float strikeRange = 0.0f;
			std::vector<Strike> strikes;
		} m_tuning;
		struct Memory
		{
			int step = -1;
			int stepFramesLeft = 0;
		} m_memory;
		Param<bool> m_handOver;
		TaskTimelines m_timelines;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeFuryStrikeTask() { return std::make_unique<FuryStrikeTask>(); }
