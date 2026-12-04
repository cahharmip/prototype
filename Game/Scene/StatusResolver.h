#pragma once
#include "../../Engine/Component/HitData.h"
#include "../Actor/Runtime/ActorStats.h"
#include "../Actor/Runtime/Event.h"
#include <memory>
#include <string>
#include <vector>

class ActorRuntime;
class EventBus;

// D-02 / D-03: the Status resolver turns this tick's HitResults into the VERDICT, and is the ONLY writer of HP and
// stats (compiler-enforced by StatWriteKey). Steps, in this order, every tick:
//   1. snapshot   every victim's attributes before anything is applied (a same-tick trade reads the same numbers)
//   2. classify   already done by the victim's hit lambda (pure: dodge window, armor, counter -> HitType)
//   3. damage     attack data (tag -> damage, stagger) x the hit type's scale x the attacker's / victim's modifier
//                 attributes (effects on top)
//   4. apply all  hp, stagger
//   5. flags      died, stagger broke, flinched
//   6. verdict    one StatusResult per hit, and verdict events on the boards (D-08): the victim's own rows /
//                 reactions decide what to DO with them (D-03: the verdict enters no state itself)
//   7. rage       (D-61) the attacker gains for landing, the victim for being hit, per hit type; nobody gains while
//                 the mode the meter pays for is on (its drain is the meter, see DrainMeters)
//   An attacker in that mode (rage.modeBreaksStagger) breaks the victim's stagger with any hit that adds stagger, as
//   if the gauge were full, so each such blow sends the victim into its hurt reaction, also when it is already
//   reacting (the victim's own reactions decide what a break means there: the enemy restarts its hurt).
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
	bool phaseEnded = false; // died with a phase left (a boss's phase line): its cutscene, not its death
	bool staggerBroke = false;
	bool flinched = false;
};

class StatusResolver
{
public:
	bool Load(const std::string& path); // false = refused (logged with every problem); it then resolves nothing
	bool IsLoaded() const { return m_loaded; }
	// every write that changes a value publishes StatChanged here (the HUD gauges listen); null = nobody is told
	void SetEventBus(EventBus* bus) { m_eventBus = bus; }
	// once the actors are loaded (Q-13): the rage names in status.json must exist on them (a typo would silently
	// give no meter), and every mode effect (rage.modeEffectTag) needs a timer, because its time left IS the drain.
	// false = refused with every problem listed, like a broken file: it then resolves nothing
	bool CheckActors(const std::vector<std::unique_ptr<ActorRuntime>>& actors);
	std::vector<StatusResult> Resolve(const std::vector<HitResult>& hits);
	// once per tick, BEFORE Resolve (an effect that ran out this tick empties the meter before a hit can refill it):
	// while a body has the mode effect (status.json rage.modeEffectTag) its rage IS the time the mode has left,
	// max x framesLeft / durationFrames on the effect's own clock; the tick the effect is gone, rage is 0.
	void DrainMeters(const std::vector<GameObject*>& bodies);
	// a boss's next phase starts: its HP back to its max (the one HP write that isn't a hit's)
	void RefillHp(GameObject* body) const;
	// the meter's names from status.json, for whoever SHOWS it (the HUD gauge reads, it never writes)
	const std::string& RageStat() const { return m_rage.stat; }
	const std::string& ModeEffectTag() const { return m_rage.modeEffectTag; }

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
	// tag "*" = any, "enemy.*" = prefix; breaksStagger: every stagger-adding hit of it breaks the gauge (a Fury strike)
	struct AttackRow { std::string tag; float damage = 1.0f; float stagger = 1.0f; bool breaksStagger = false; };
	struct HitTypeRow { float damageScale = 1.0f; bool addsStagger = false; };
	const AttackRow* FindAttack(const std::string& tag) const;
	void Post(GameObject* who, const char* eventId, const EventPayload& payload) const;
	void Write(GameObject* body, ActorStats& attributes, int slot, float value, const StatWriteKey& key) const;

	// D-61 rage meter: gain per hit type (by HitType) for landing it / for taking it. D-60's parry gain is a row
	// for later: no parry exists yet, so nothing reads it (the file still names it so the number has its home).
	struct RageRow
	{
		std::string stat = "rage";
		float onLanding[5] = {};
		float onTaken[5] = {};
		float onParry = 0.0f;
		std::string modeEffectTag; // the effect the full meter pays for: no gain while it is on, the meter drains with it
		bool modeBreaksStagger = false; // while the attacker is in that mode, every stagger-adding hit breaks the gauge
	};
	bool InMode(GameObject* body) const;
	void GainRage(GameObject* body, float amount, const StatWriteKey& key) const;

	bool m_loaded = false;
	EventBus* m_eventBus = nullptr;
	RageRow m_rage;
	std::vector<GameObject*> m_draining; // bodies whose mode was on last tick: the tick it is gone, their meter is 0
	std::string m_hp = "hp", m_stagger = "stagger", m_staggerMax = "staggerMax";
	std::string m_damageDealt = "damageDealt", m_damageTaken = "damageTaken";
	std::vector<AttackRow> m_attacks;
	HitTypeRow m_hitTypes[5]; // by HitType
	std::vector<EventDecl> m_verdicts;
};
