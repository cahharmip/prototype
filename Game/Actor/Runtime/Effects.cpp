#include "Effects.h"
#include <algorithm>

int EffectSet::Find(const std::string& id) const
{
	if (m_defs == nullptr) return -1;
	for (size_t i = 0; i < m_defs->size(); ++i) if ((*m_defs)[i].id == id) return (int)i;
	return -1;
}

void EffectSet::Add(int def)
{
	if (m_defs == nullptr || def < 0 || def >= (int)m_defs->size()) return;
	for (Active& a : m_active)
	{
		if (a.def != def) continue;
		a.stacks = (std::min)(a.stacks + 1, (std::max)(1, (*m_defs)[def].maxStacks));
		a.age = 0.0f;
		return;
	}
	m_active.push_back({ def, 1, 0.0f });
}

void EffectSet::Remove(int def)
{
	std::erase_if(m_active, [def](const Active& a) { return a.def == def; });
}

int EffectSet::Stacks(int def) const
{
	for (const Active& a : m_active) if (a.def == def) return a.stacks;
	return 0;
}

bool EffectSet::HasTag(const std::string& tag) const
{
	for (const Active& a : m_active) if ((*m_defs)[a.def].tag == tag) return true;
	return false;
}

float EffectSet::FramesLeft(int def) const
{
	for (const Active& a : m_active)
		if (a.def == def) return (*m_defs)[def].durationFrames > 0 ? (*m_defs)[def].durationFrames - a.age : -1.0f;
	return -1.0f;
}

void EffectSet::Tick(const ClockSteps& steps)
{
	for (size_t i = 0; i < m_active.size();)
	{
		Active& a = m_active[i];
		const EffectDef& d = (*m_defs)[a.def];
		if (d.durationFrames > 0)
		{
			a.age += steps.Of(d.clock);
			if (a.age >= (float)d.durationFrames) { m_active.erase(m_active.begin() + i); continue; }
		}
		++i;
	}
}

float EffectSet::Modify(const std::string& statId, float value) const
{
	if (m_defs == nullptr) return value;
	// adds first, then the multipliers: the order a designer expects from "+2, then x1.5"
	for (const Active& active : m_active)
		for (const ModifierDef& modifier : (*m_defs)[active.def].modifiers)
			if (modifier.op == ModifierOp::Add && modifier.stat == statId) value += modifier.amount * (float)active.stacks;
	for (const Active& active : m_active)
		for (const ModifierDef& modifier : (*m_defs)[active.def].modifiers)
		{
			if (modifier.stat != statId) continue;
			if (modifier.op == ModifierOp::Multiply) value *= modifier.amount;
			else if (modifier.op == ModifierOp::MultiplyPerStack) value *= 1.0f + modifier.amount * (float)active.stacks;
		}
	return value;
}
