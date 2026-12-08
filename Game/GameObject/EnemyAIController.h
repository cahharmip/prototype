#pragma once
#include "../../Engine/Core/Headless.h"
#include "../Actor/Runtime/InputActions.h"
#include <random>
#include <string>
#include <vector>

class EnemyAIController
{
public:
	struct Tuning
	{
		float attackRange = 4.0f;
		float cooldownSeconds = 1.0f;
		float runInDistance = 2.5f;
		int forcedAttack = -1;
	};

	static const std::vector<std::string>& GetCycleAttacks();
	static const std::vector<std::string>& GetRunInAttacks();

	Tuning& GetTuning() { return m_tuning; }
	void ReadTuning(const std::string& actorFile);

	void RunCooldown(float deltaTime) { if (m_cooldown > 0.0f) m_cooldown -= deltaTime; }
	void RestartCooldown() { m_cooldown = m_tuning.cooldownSeconds; }
	bool CooldownOver() const { return m_cooldown <= 0.0f; }
	bool WantsRoar(float distance) const { return CooldownOver() && distance <= m_tuning.attackRange; }
	bool ReachedRunIn(float distance) const { return distance <= m_tuning.runInDistance; }

	void BindActions(const InputActionSet& input, std::vector<std::string>& problems);
	void PressActions(InputActionSet& input, bool hasTarget, float distance) const;

	float PickStrafeSide();
	std::string PickRunInAttack();
	std::string PickCycleAttack();

	void ForceNextAttack(const std::string& name) { m_headlessAttack = name; m_cooldown = 0.0f; }
	void SetRepeatAttack(const std::string& name) { m_repeatAttack = name; }

private:
	std::string Override(std::string picked);

	Tuning m_tuning;
	int m_engageAction = -1;
	int m_roarAction = -1;
	int m_approachAction = -1;
	int m_strikeAction = -1;
	float m_cooldown = 10.0f;
	size_t m_nextCycle = 0;
	std::string m_repeatAttack;
	std::string m_headlessAttack;
	std::mt19937 m_rng{ Headless::Active() ? Headless::Seed() : std::random_device{}() };
};
