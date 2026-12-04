#include "EnemyTask.h"

// Roaring: in range after the cooldown. Picks the cycle's next attack, roars (the Director hears it); done when the roar has played.
namespace
{
	class EnemyRoarTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::Roaring);
			m_enemy->SetPendingAttack(m_enemy->Ai().PickCycleAttack());
			m_enemy->PlayStateTimeline(m_tuning.timeline, true);
			m_enemy->AnnounceRoar();
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->TrackTarget();
		}
		bool Done() const override { return m_enemy->IsTimelineFinished(); }

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyRoarTask() { return std::make_unique<EnemyRoarTask>(); }
