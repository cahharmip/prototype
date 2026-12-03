#pragma once
#include "Effects.h"
#include <algorithm>
#include <string>
#include <vector>

// Every number a character has (hp, stagger, rage, moveSpeed …), one descriptor each: id, name, unit, min, max,
// default. Whoever needs a value reads it by id; the editor shows them all. What everyone reads is the stored value
// with the active effects' modifiers on top (EffectSet stays its own thing).
// During play ONLY the Status resolver changes a value. The compiler enforces it: SetBase / SetValue need a
// StatWriteKey, and only StatusResolver can make one (passkey idiom). Declare is load time.
class StatWriteKey
{
	friend class StatusResolver;
	StatWriteKey() = default;
};

struct StatDecl
{
	std::string id;
	std::string name;
	std::string unit;          // shown next to the value ("m/s", "x"); empty = a plain count
	float min = 0.0f;
	float max = 0.0f;
	float defaultValue = 0.0f; // the value at load
};

class ActorStats
{
public:
	bool Declare(const StatDecl& decl) // false = the id is already declared
	{
		if (Find(decl.id) >= 0) return false;
		m_decls.push_back(decl);
		m_base.push_back(std::clamp(decl.defaultValue, decl.min, decl.max));
		return true;
	}
	void SetEffects(const EffectSet* effects) { m_effects = effects; }
	int Find(const std::string& id) const
	{
		for (size_t slot = 0; slot < m_decls.size(); ++slot) if (m_decls[slot].id == id) return (int)slot;
		return -1;
	}

	float Base(int slot) const { return m_base[slot]; }
	float Value(int slot) const { return m_effects != nullptr ? m_effects->Modify(m_decls[slot].id, m_base[slot]) : m_base[slot]; }
	float Min(int slot) const { return m_decls[slot].min; }
	float Max(int slot) const { return m_decls[slot].max; }
	// by id, with the value to use when the actor has no such stat (a resolver asking every victim)
	float ValueOr(const std::string& id, float fallback) const { const int slot = Find(id); return slot < 0 ? fallback : Value(slot); }
	float GetValue(const std::string& id) const { return ValueOr(id, 0.0f); }

	void SetBase(StatWriteKey, int slot, float value) { m_base[slot] = std::clamp(value, m_decls[slot].min, m_decls[slot].max); }
	bool SetValue(StatWriteKey key, const std::string& id, float value) // false = no such stat
	{
		const int slot = Find(id);
		if (slot < 0) return false;
		SetBase(key, slot, value);
		return true;
	}

	const std::vector<StatDecl>& GetStats() const { return m_decls; }
	size_t Size() const { return m_decls.size(); }

private:
	std::vector<StatDecl> m_decls;
	std::vector<float> m_base;
	const EffectSet* m_effects = nullptr;
};
