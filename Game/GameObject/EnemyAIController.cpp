#include "EnemyAIController.h"

const std::vector<std::string>& EnemyAIController::CycleAttacks()
{
	static const std::vector<std::string> names = { "attack", "attack_pattern1", "attack_pattern2", "attack_pattern3" };
	return names;
}

const std::vector<std::string>& EnemyAIController::RunInAttacks()
{
	// basic = hook L + R, the fastest (never in the cycle); pattern 1 = punch, hook, thrust
	static const std::vector<std::string> names = { "attack_basic", "attack_pattern1" };
	return names;
}

float EnemyAIController::PickStrafeSide()
{
	return (m_rng() % 2 == 0) ? 1.0f : -1.0f;
}

std::string EnemyAIController::PickRunInAttack()
{
	return Override(RunInAttacks()[m_rng() % RunInAttacks().size()]);
}

std::string EnemyAIController::PickCycleAttack()
{
	const std::vector<std::string>& cycle = CycleAttacks();
	if (m_tuning.forcedAttack >= 0 && m_tuning.forcedAttack < (int)cycle.size()) return Override(cycle[m_tuning.forcedAttack]);

	const std::string& name = cycle[m_nextCycle];
	m_nextCycle = (m_nextCycle + 1) % cycle.size();
	return Override(name);
}

std::string EnemyAIController::Override(std::string picked)
{
	if (!m_repeatAttack.empty()) picked = m_repeatAttack;
	if (!m_headlessAttack.empty())
	{
		picked = m_headlessAttack;
		m_headlessAttack.clear();
	}
	return picked;
}
