#include "TaskTuning.h"
#include "TaskTimelines.h"
#include "../Body/BodyMotor.h"
#include "../../GameObject/ArenaMover.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include <cfloat>
#include <cmath>

namespace
{
	class StrikeTask : public Task
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance, std::vector<std::string>& problems) override
		{
			m_timelines.BindParams(schema, instance);
			std::string comboParam;
			if (TaskTuning::Text(tuning, "comboParam", comboParam, problems))
			{
				m_comboStep.Bind(schema, instance, comboParam, problems);
				const int slot = ParamTable::FindIn(schema, comboParam);
				if (slot >= 0 && !schema[slot].keepOnRestart)
					problems.push_back("param \"" + comboParam + "\" (the combo hit) needs \"keepOnRestart\": true, or every hit is the first");
			}
			TaskTuning::Text(tuning, "attackTag", m_tuning.attackTag, problems);
			TaskTuning::Num(tuning, "turnSpeed", m_tuning.turnSpeed, problems);
			TaskTuning::Num(tuning, "strikeRange", m_tuning.strikeRange, problems);
			TaskTuning::Num(tuning, "stepInMax", m_tuning.stepInMax, problems);
			TaskTuning::Num(tuning, "aimDot", m_tuning.aimDot, problems);
			auto combo = tuning.find("combo");
			if (combo == tuning.end() || !combo->is_array() || combo->empty()) problems.push_back("tuning \"combo\" needs at least one strike");
			else for (const nlohmann::json& s : *combo) { Strike strike; if (ReadStrike(s, strike, problems)) m_tuning.combo.push_back(strike); }
			auto leap = tuning.find("leap");
			m_tuning.hasLeap = leap != tuning.end();
			if (m_tuning.hasLeap && !leap->is_object()) problems.push_back("tuning \"leap\" (the opener from far away) must be an object, or left out for no leap");
			else if (m_tuning.hasLeap)
			{
				ReadStrike(*leap, m_tuning.leap, problems);
				TaskTuning::Num(*leap, "rangeMax", m_tuning.leapRangeMax, problems);
			}
		}

		void Bind(ActorRuntime& actor, std::vector<std::string>& problems) override
		{
			m_actor = &actor;
			m_body = TaskTuning::BodyOf(actor);
			if (m_body == nullptr) return;
			for (size_t i = 0; i < m_tuning.combo.size(); ++i) AddTimeline(actor, m_tuning.combo[i], "combo[" + std::to_string(i) + "].timeline", problems);
			if (m_tuning.hasLeap) AddTimeline(actor, m_tuning.leap, "leap.timeline", problems);
		}

		void Enter(TaskContext&) override
		{
			if (m_body == nullptr) return;
			const bool chained = m_actor->behavior.Previous() == m_actor->behavior.Current();
			m_memory.leaping = !chained && WantsLeap();
			if (m_memory.leaping)
			{
				m_body->BeginAttack(m_tuning.attackTag, false, m_tuning.leap.side);
				m_comboStep.Set(-1);
				m_memory.stepFramesLeft = 0;
				m_timelines.Play(m_tuning.leap.timeline, true);
				return;
			}
			m_comboStep.Set(chained ? (m_comboStep.Get() + 1) % (int)m_tuning.combo.size() : 0);
			const Strike& strike = m_tuning.combo[m_comboStep.Get()];
			m_body->BeginAttack(m_tuning.attackTag, false, strike.side);
			m_timelines.Play(strike.timeline, true);
			StartStrikeStep(m_timelines.Doc(strike.timeline));
		}

		void Update(TaskContext& ctx) override
		{
			if (m_body == nullptr) return;
			m_body->Motor()->TurnTowardLockTarget(ctx.deltaTime, m_tuning.turnSpeed);
			if (!m_memory.leaping) UpdateStrikeStep();
		}

		bool Done() const override { return m_body != nullptr && m_body->Playlist()->IsCurrentFinished(); }

	private:
		struct Strike
		{
			std::string file;
			int timeline = -1;
			SwingSide side = SwingSide::Straight;
		};
		bool ReadStrike(const nlohmann::json& s, Strike& out, std::vector<std::string>& problems)
		{
			return TaskTuning::Text(s, "timeline", out.file, problems) & TaskTuning::Swing(s, "side", out.side, problems);
		}
		void AddTimeline(ActorRuntime& actor, Strike& s, const std::string& key, std::vector<std::string>& problems)
		{
			s.timeline = m_timelines.Add(*m_body, actor.id, s.file, "strike." + s.file, key, problems);
			if (s.timeline >= 0 && TaskTimelines::FirstHitFrame(m_timelines.Doc(s.timeline)) < 0)
				problems.push_back("tuning \"" + key + "\": \"" + s.file + "\" has no hitbox bar (the step-in lands on its first one)");
		}

		bool WantsLeap() const
		{
			const BodyMotor* motor = m_body->Motor();
			if (!m_tuning.hasLeap || motor->LockTarget() == nullptr) return false;
			const DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) return false;
			const float yawRad = DirectX::XMConvertToRadians(m_body->transform->GetRotation().y);
			const float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
			const bool aimed = motor->IsLockedOn() || facingDot > m_tuning.aimDot;
			return aimed && distance > m_tuning.strikeRange + m_tuning.stepInMax && distance <= m_tuning.leapRangeMax;
		}

		void StartStrikeStep(const TimelineFile::Doc& doc)
		{
			m_memory.stepFramesLeft = 0;
			const BodyMotor* motor = m_body->Motor();
			if (motor->LockTarget() == nullptr) return;
			const DirectX::XMFLOAT3 pos = m_body->transform->GetPosition();
			const DirectX::XMFLOAT3 targetPos = motor->LockTarget()->transform->GetPosition();
			const float dx = targetPos.x - pos.x;
			const float dz = targetPos.z - pos.z;
			const float distance = sqrtf(dx * dx + dz * dz);
			if (distance < FLT_EPSILON) return;
			const float yawRad = DirectX::XMConvertToRadians(m_body->transform->GetRotation().y);
			const float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
			const bool aimed = motor->IsLockedOn() || facingDot > m_tuning.aimDot;
			if (!aimed || fabsf(distance - m_tuning.strikeRange) > m_tuning.stepInMax) return;
			m_memory.stepFramesLeft = TaskTimelines::TicksTo(doc, TaskTimelines::FirstHitFrame(doc));
		}

		void UpdateStrikeStep()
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
			float turnSpeed = 0.0f;
			float strikeRange = 0.0f;
			float stepInMax = 0.0f;
			float aimDot = 0.0f;
			std::vector<Strike> combo;
			bool hasLeap = false;
			Strike leap;
			float leapRangeMax = 0.0f;
		} m_tuning;
		struct Memory
		{
			bool leaping = false;
			int stepFramesLeft = 0;
		} m_memory;
		Param<int> m_comboStep;
		TaskTimelines m_timelines;
		ActorRuntime* m_actor = nullptr;
		ActorBody* m_body = nullptr;
	};
}

std::unique_ptr<Task> MakeStrikeTask() { return std::make_unique<StrikeTask>(); }
