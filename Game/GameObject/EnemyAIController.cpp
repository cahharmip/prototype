#include "EnemyAIController.h"
#include "../Data/DataProblems.h"
#include "../Data/DataReader.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <sstream>

void EnemyAIController::ReadTuning(const std::string& actorFile)
{
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const nlohmann::json root = nlohmann::json::parse(text.str(), nullptr, false);
	if (!root.is_object() || !root.contains("controller")) return;
	DataProblems problems;
	{
		DataReader section(root["controller"], "controller", problems);
		section.Number("attackRange", m_tuning.attackRange, 0.5f, 20.0f);
		section.Number("cooldownSeconds", m_tuning.cooldownSeconds, 0.0f, 10.0f);
		section.Number("runInDistance", m_tuning.runInDistance, 0.5f, 10.0f);
	}
	problems.Log(actorFile + " (controller)");
}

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

void EnemyAIController::BindActions(const InputActionSet& input, std::vector<std::string>& problems)
{
	const std::pair<const char*, int*> actions[] = { { "engage", &m_engageAction }, { "roar", &m_roarAction }, { "approach", &m_approachAction }, { "strike", &m_strikeAction } };
	for (const auto& [id, slot] : actions)
	{
		*slot = input.Find(id);
		if (*slot < 0) problems.push_back(std::string("inputActions: no \"") + id + "\" (its AI controller presses it)");
	}
}

void EnemyAIController::PressActions(InputActionSet& input, bool hasTarget, float distance) const
{
	std::vector<bool> pressed(input.Defs().size(), false);
	std::vector<bool> held(input.Defs().size(), false);
	if (m_engageAction >= 0) held[m_engageAction] = hasTarget;
	if (m_roarAction >= 0) pressed[m_roarAction] = hasTarget && WantsRoar(distance);
	if (m_approachAction >= 0) pressed[m_approachAction] = CooldownOver();
	if (m_strikeAction >= 0) pressed[m_strikeAction] = ReachedRunIn(distance);
	input.Inject(pressed, held);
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
