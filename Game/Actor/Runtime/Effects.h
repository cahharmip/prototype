#pragma once
#include "Signal.h"
#include <string>
#include <vector>

enum class ModifierOp { Add, Multiply, MultiplyPerStack };

struct ModifierDef
{
	std::string stat;
	ModifierOp op = ModifierOp::Multiply;
	float amount = 1.0f;
};

struct EffectDef
{
	std::string id;
	std::string name;
	std::string tag;
	int durationFrames = 0;
	DurationClock clock = DurationClock::World;
	int maxStacks = 1;
	std::vector<ModifierDef> modifiers;
	std::string announce;
};

class EffectSet
{
public:
	void SetDefs(const std::vector<EffectDef>* defs) { m_defs = defs; m_active.clear(); }
	int Find(const std::string& id) const;

	void Add(int def);
	void Remove(int def);
	bool Has(int def) const { return Stacks(def) > 0; }
	int Stacks(int def) const;
	bool HasTag(const std::string& tag) const;
	float FramesLeft(int def) const;

	void Tick(const ClockSteps& steps);
	float Modify(const std::string& statId, float value) const;

	struct Active { int def = -1; int stacks = 0; float age = 0.0f; };
	const std::vector<Active>& GetActiveEffects() const { return m_active; }
	const std::vector<EffectDef>* GetDefs() const { return m_defs; }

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
