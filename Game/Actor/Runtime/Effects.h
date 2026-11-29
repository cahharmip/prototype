#pragma once
#include "Event.h"
#include <string>
#include <vector>

// Effects (D-06: there is no "Status layer"; what was status is an effect set). An effect is data:
// a tag, how long it lasts (frames on a declared clock), how many times it stacks, and modifiers on attributes.
// Adding an effect that is already on adds a stack (up to maxStacks) and refreshes its time (refresh-on-add).
//   modifier ops:  add              value + amount x stacks
//                  multiply         value x amount
//                  multiplyPerStack value x (1 + amount x stacks)   e.g. moveSpeed, Rush perStack 0.25 (D-42)
enum class ModifierOp { Add, Multiply, MultiplyPerStack };

struct ModifierDef
{
	std::string attribute; // attribute id
	ModifierOp op = ModifierOp::Multiply;
	float amount = 1.0f;
};

struct EffectDef
{
	std::string id;
	std::string name;
	std::string tag;
	int durationFrames = 0; // 0 = until removed
	DurationClock clock = DurationClock::World;
	int maxStacks = 1;
	std::vector<ModifierDef> modifiers;
	// optional: an event of the actor's file, posted to the Director's inbox whenever the stack count changes (added,
	// stacked, removed, run out), payload value = the stacks now (0 = gone). How the Director learns of a change
	// without polling (D-31) or each row that adds / removes the effect also posting (an expiry has no row).
	std::string announce;
};

class EffectSet
{
public:
	void SetDefs(const std::vector<EffectDef>* defs) { m_defs = defs; m_active.clear(); }
	int Find(const std::string& id) const;

	void Add(int def);    // +1 stack (capped), time refreshed
	void Remove(int def); // all stacks
	bool Has(int def) const { return Stacks(def) > 0; }
	int Stacks(int def) const;
	bool HasTag(const std::string& tag) const;
	float FramesLeft(int def) const; // -1 = no timer

	void Tick(const ClockSteps& steps); // timers on each effect's own clock; expired effects are removed
	float Modify(const std::string& attribute, float value) const;

	struct Active { int def = -1; int stacks = 0; float age = 0.0f; };
	const std::vector<Active>& ActiveEffects() const { return m_active; }
	const std::vector<EffectDef>* Defs() const { return m_defs; }

private:
	const std::vector<EffectDef>* m_defs = nullptr;
	std::vector<Active> m_active;
};

inline bool ParseModifierOp(const std::string& s, ModifierOp& out)
{
	if (s == "add") out = ModifierOp::Add;
	else if (s == "multiply") out = ModifierOp::Multiply;
	else if (s == "multiplyPerStack") out = ModifierOp::MultiplyPerStack;
	else return false;
	return true;
}
