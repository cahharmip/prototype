#include "EnemyTask.h"

// PhaseBreak: HP 0 before its last phase. No target; the clip up to the actor file's hold frame, then held until a cutscene lets go.
namespace
{
	class EnemyPhaseBreakTask : public EnemyTask
	{
	public:
		void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>&, ParamTable&, std::vector<std::string>& problems) override
		{
			ReadTimeline(tuning, "timeline", m_tuning.timeline, problems);
		}
		void Enter(TaskContext&) override
		{
			m_enemy->EnterState(Enemy::State::PhaseBreak);
			m_enemy->EnterPhaseBreak(m_tuning.timeline);
		}
		void Update(TaskContext& ctx) override
		{
			m_enemy->HoldPhaseBreakPose(m_tuning.timeline);
		}

	private:
		struct Tuning
		{
			std::string timeline; // the state timeline it plays
		} m_tuning;
	};
}

std::unique_ptr<Task> MakeEnemyPhaseBreakTask() { return std::make_unique<EnemyPhaseBreakTask>(); }
