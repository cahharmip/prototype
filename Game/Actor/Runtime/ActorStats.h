#pragma once
#include "Effects.h"
#include <algorithm>
#include <string>
#include <vector>

class StatWriteKey
{
	friend class StatusResolver;
	StatWriteKey() = default;
};

struct StatDecl
{
	std::string id;
	std::string name;
	std::string unit;
	float min = 0.0f;
	float max = 0.0f;
	float defaultValue = 0.0f;
};

class ActorStats
{
public:
	bool Declare(const StatDecl& decl)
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
	float ValueOr(const std::string& id, float fallback) const { const int slot = Find(id); return slot < 0 ? fallback : Value(slot); }
	float GetValue(const std::string& id) const { return ValueOr(id, 0.0f); }

	void SetBase(StatWriteKey, int slot, float value) { m_base[slot] = std::clamp(value, m_decls[slot].min, m_decls[slot].max); }
	bool SetValue(StatWriteKey key, const std::string& id, float value)
	{
		const int slot = Find(id);
		if (slot < 0) return false;
		SetBase(key, slot, value);
		return true;
	}

	const std::vector<StatDecl>& GetStats() const { return m_decls; }
	size_t GetSize() const { return m_decls.size(); }

private:
	std::vector<StatDecl> m_decls;
	std::vector<float> m_base;
	const EffectSet* m_effects = nullptr;
};
