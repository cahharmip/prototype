#pragma once
#include "../../Engine/Core/Headless.h"
#include "../Actor/Runtime/InputActions.h"
#include <random>
#include <string>
#include <vector>

// The boss's decisions (the Pawn / Controller split): when its cooldown is over, roar in range or run in,
// which side it strafes to, which attack comes next. It presses the enemy's input actions (its actor file's
// "inputActions") that its behavior's rows read; its states' Tasks ask it for the picks. It never moves the body.
class EnemyAIController
{
public:
	struct Tuning
	{
		float attackRange = 4.0f;     // in range after the cooldown: a roar, then the next attack of the cycle
		float cooldownSeconds = 1.0f; // strafing between two attacks
		float runInDistance = 2.5f;   // a run-in stops and attacks at this distance
		int forcedAttack = -1;        // F1 "Next attack": -1 = the cycle, else always this one of CycleAttacks
	};

	// after a roar, in this order (the F1 "Next attack" list too)
	static const std::vector<std::string>& CycleAttacks();
	// after a run-in, one of these at random
	static const std::vector<std::string>& RunInAttacks();

	Tuning& GetTuning() { return m_tuning; }
	// its numbers from the actor file's "controller" section (problems logged with the file's name; none: the defaults)
	void ReadTuning(const std::string& actorFile);

	void RunCooldown(float deltaTime) { if (m_cooldown > 0.0f) m_cooldown -= deltaTime; }
	void RestartCooldown() { m_cooldown = m_tuning.cooldownSeconds; }
	bool CooldownOver() const { return m_cooldown <= 0.0f; }
	bool WantsRoar(float distance) const { return CooldownOver() && distance <= m_tuning.attackRange; }
	bool ReachedRunIn(float distance) const { return distance <= m_tuning.runInDistance; }

	// the actions it presses, by id: a missing one is a problem (its rows could never hold)
	void BindActions(const InputActionSet& input, std::vector<std::string>& problems);
	// this tick's presses, from what it sees: engage held while it has a target; roar (cooldown over, in range),
	// approach (cooldown over), strike (within the run-in distance) pressed
	void PressActions(InputActionSet& input, bool hasTarget, float distance) const;

	float PickStrafeSide(); // +1 = to its right, -1 = to its left
	std::string PickRunInAttack();
	std::string PickCycleAttack();

	// headless enemy_attack: the next pick is this one and the cooldown ends now
	void ForceNextAttack(const std::string& name) { m_headlessAttack = name; m_cooldown = 0.0f; }
	// tuning help (enemy_attack_test.json): every pick is this attack; "" = its own picks again
	void SetRepeatAttack(const std::string& name) { m_repeatAttack = name; }

private:
	// after the normal pick, so the random stream stays the same as a run without the override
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
	std::mt19937 m_rng{ Headless::Active() ? Headless::Seed() : std::random_device{}() }; // headless: --seed fixes the strafe side and the run-in pick
};
