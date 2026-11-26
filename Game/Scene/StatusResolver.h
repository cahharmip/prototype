#pragma once
#include "../../Engine/Component/HitData.h"
#include "../Actor/Runtime/Event.h"
#include <string>
#include <vector>

// D-02 / D-03: the Status resolver turns this tick's HitResults into the VERDICT, and is the ONLY writer of HP and
// attributes (Q-06, compiler-enforced by AttributeWriteKey). Steps, in this order, every tick:
//   1. snapshot   every victim's attributes before anything is applied (a same-tick trade reads the same numbers)
//   2. classify   already done by the victim's hit lambda (pure: dodge window, armor, counter -> HitType)
//   3. damage     attack data (tag -> damage, stagger) x the hit type's scale x the attacker's / victim's modifier
//                 attributes (effects on top)
//   4. apply all  hp, stagger
//   5. flags      died, stagger broke, flinched
//   6. verdict    one StatusResult per hit, and verdict events on the boards (D-08): the victim's own rows /
//                 reactions decide what to DO with them (D-03: the verdict enters no state itself)
// Its numbers are data: Game/Assets/Tuning/status.json (refused as a whole with every problem listed, Q-13).
struct StatusResult
{
	GameObject* attacker = nullptr;
	GameObject* victim = nullptr;
	HitType type = HitType::None;
	float damage = 0.0f;
	float hpBefore = 0.0f;
	float hpAfter = 0.0f;
	bool died = false;
	bool staggerBroke = false;
	bool flinched = false;
};

class StatusResolver
{
public:
	bool Load(const std::string& path); // false = refused (logged with every problem); it then resolves nothing
	bool IsLoaded() const { return m_loaded; }
	std::vector<StatusResult> Resolve(const std::vector<HitResult>& hits);

	// the verdict events it posts, for the actor loader (rows may wait for them) and the Director's cue table
	std::vector<std::string> VerdictEventIds() const;

	// the event ids C++ posts (their lifetime / clock / display name are data)
	static constexpr const char* kDamaged = "Damaged";
	static constexpr const char* kDied = "Died";
	static constexpr const char* kStaggerBroke = "StaggerBroke";
	static constexpr const char* kFlinched = "Flinched";
	static constexpr const char* kCountered = "Countered";         // to the one countered
	static constexpr const char* kCounterLanded = "CounterLanded"; // to the one who countered
	static constexpr const char* kPerfectDodged = "PerfectDodged"; // to the one who dodged
	static constexpr const char* kAbsorbed = "Absorbed";           // to the one whose armor took it
	static constexpr const char* kHitLanded = "HitLanded";         // to the attacker of a normal hit

private:
	struct AttackRow { std::string tag; float damage = 1.0f; float stagger = 1.0f; }; // tag "*" = any, "enemy.*" = prefix
	struct HitTypeRow { float damageScale = 1.0f; bool addsStagger = false; };
	const AttackRow* FindAttack(const std::string& tag) const;
	void Post(GameObject* who, const char* eventId, const EventPayload& payload) const;

	bool m_loaded = false;
	std::string m_hp = "hp", m_stagger = "stagger", m_staggerMax = "staggerMax";
	std::string m_damageDealt = "damageDealt", m_damageTaken = "damageTaken";
	std::vector<AttackRow> m_attacks;
	HitTypeRow m_hitTypes[5]; // by HitType
	std::vector<EventDecl> m_verdicts;
};
