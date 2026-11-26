#pragma once
#include "Effects.h"
#include <algorithm>
#include <string>
#include <vector>

// Attributes (D-51: effect parameters the designer creates, e.g. hp, stagger, moveSpeed). A base value per
// attribute; what everyone reads is the base with the active effects' modifiers on top.
// Q-06 / D-10: ONLY the Status resolver writes them during play. That is enforced by the compiler: SetBase needs
// an AttributeWriteKey, and only StatusResolver can make one (passkey idiom). Declare is set-up (load) time.
class AttributeWriteKey
{
	friend class StatusResolver;
	AttributeWriteKey() = default;
};

struct AttributeDecl
{
	std::string id;
	std::string name;
	float base = 0.0f;
	float min = 0.0f;
	float max = 0.0f;
};

class AttributeSet
{
public:
	bool Declare(const AttributeDecl& decl) // false = the id is already declared
	{
		if (Find(decl.id) >= 0) return false;
		m_decls.push_back(decl);
		m_base.push_back(std::clamp(decl.base, decl.min, decl.max));
		return true;
	}
	void SetEffects(const EffectSet* effects) { m_effects = effects; }
	int Find(const std::string& id) const
	{
		for (size_t i = 0; i < m_decls.size(); ++i) if (m_decls[i].id == id) return (int)i;
		return -1;
	}

	float Base(int slot) const { return m_base[slot]; }
	float Value(int slot) const { return m_effects != nullptr ? m_effects->Modify(m_decls[slot].id, m_base[slot]) : m_base[slot]; }
	// by id, with the value to use when the actor has no such attribute (a resolver asking every victim)
	float ValueOr(const std::string& id, float fallback) const { int s = Find(id); return s < 0 ? fallback : Value(s); }
	float Max(int slot) const { return m_decls[slot].max; }
	void SetBase(AttributeWriteKey, int slot, float value) { m_base[slot] = std::clamp(value, m_decls[slot].min, m_decls[slot].max); }

	const std::vector<AttributeDecl>& Decls() const { return m_decls; }
	size_t Size() const { return m_decls.size(); }

private:
	std::vector<AttributeDecl> m_decls;
	std::vector<float> m_base;
	const EffectSet* m_effects = nullptr;
};
