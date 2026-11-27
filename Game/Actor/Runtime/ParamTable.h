#pragma once
#include <string>
#include <vector>
#include <type_traits>

// State params (ステートパラメータ, D-54 / D-10): the values one state declares (e.g. canAction) live in that state's
// INSTANCE table: built from the declared + inherited defaults when the state is entered, dropped when it is left
// (Unreal StateTree instance data). Nothing of it survives on the actor between two visits (Q-01).
// Each param has a stable id (what rows, timelines and C++ refer to) and a display name (what the editor shows),
// so a rename never breaks a reference (Q-12).
// C++ never looks a name up per frame: a Param<T> is a slot index, bound by id ONCE at load. An id the state does
// not declare (or declares with another type) is a load problem, never a silent default mid-fight.
enum class ParamType { Bool, Int, Float };

struct ParamDecl
{
	std::string id;
	std::string name;
	ParamType type = ParamType::Bool;
	float defaultValue = 0.0f; // bool 0 / 1, int whole
	// the state entering ITSELF again (a restartable state: a combo's next hit) keeps this value instead of the
	// default. Any other entry starts from the default. The one declared home for memory across re-entries
	bool keepOnRestart = false;
};

inline const char* ParamTypeName(ParamType type)
{
	switch (type)
	{
	case ParamType::Bool: return "bool";
	case ParamType::Int: return "int";
	default: return "float";
	}
}

// One state's values, in the order of its resolved schema (inherited first, then its own). Every value is a float
// underneath: bool and int are stored exactly, and a row compares one kind of number.
class ParamTable
{
public:
	void Reset(const std::vector<ParamDecl>* schema)
	{
		m_schema = schema;
		m_values.clear();
		if (schema != nullptr)
			for (const ParamDecl& d : *schema) m_values.push_back(d.defaultValue);
	}
	void Clear() { m_schema = nullptr; m_values.clear(); }

	int Find(const std::string& id) const { return m_schema != nullptr ? FindIn(*m_schema, id) : -1; }
	static int FindIn(const std::vector<ParamDecl>& schema, const std::string& id)
	{
		for (size_t i = 0; i < schema.size(); ++i) if (schema[i].id == id) return (int)i;
		return -1;
	}

	size_t Size() const { return m_values.size(); }
	float Number(int slot) const { return m_values[slot]; }
	void SetNumber(int slot, float value)
	{
		const ParamType t = (*m_schema)[slot].type;
		m_values[slot] = t == ParamType::Bool ? (value != 0.0f ? 1.0f : 0.0f) : t == ParamType::Int ? (float)(int)value : value;
	}
	const ParamDecl& Decl(int slot) const { return (*m_schema)[slot]; }
	const std::vector<ParamDecl>* Schema() const { return m_schema; }

private:
	const std::vector<ParamDecl>* m_schema = nullptr;
	std::vector<float> m_values;
};

template <class T> constexpr ParamType ParamTypeOf();
template <> constexpr ParamType ParamTypeOf<bool>() { return ParamType::Bool; }
template <> constexpr ParamType ParamTypeOf<int>() { return ParamType::Int; }
template <> constexpr ParamType ParamTypeOf<float>() { return ParamType::Float; }

// A typed handle into one state's instance table. Reads and writes are an index, no string work.
// Bound against the state's schema at load; the table it reads is rebuilt (same order) every time the state is
// entered, so the slot stays valid for the state's whole life.
// It belongs to THAT state: while the shared table holds another state's instance, a write is ignored and a read
// gives the default. So nothing that outlives the state (its timeline resetting its tracks when the next state's
// timeline starts) can reach the next state's values, and no Task has to guard its own callbacks (Q-01).
template <class T>
class Param
{
public:
	void Bind(const std::vector<ParamDecl>& schema, ParamTable& table, const std::string& id, std::vector<std::string>& problems)
	{
		m_slot = ParamTable::FindIn(schema, id);
		if (m_slot < 0 || schema[m_slot].type != ParamTypeOf<T>())
		{
			problems.push_back("param \"" + id + "\" (" + ParamTypeName(ParamTypeOf<T>()) + ") is not declared by this state or its parents");
			m_table = nullptr;
			m_slot = -1;
			return;
		}
		m_table = &table;
		// the schema's storage, not the vector: the loader moves the state (and its schema vector) into the layer
		// after this, and a move keeps the storage
		m_schema = schema.data();
	}
	bool IsBound() const { return m_table != nullptr; }
	// the table holds this handle's state right now (entered, not yet left)
	bool IsCurrent() const { return m_table != nullptr && m_table->Schema() != nullptr && m_table->Schema()->data() == m_schema; }

	T Get() const
	{
		if (!IsCurrent()) return T{}; // another state's instance, or a refused file (already reported)
		const float v = m_table->Number(m_slot);
		if constexpr (std::is_same_v<T, bool>) return v != 0.0f;
		else return (T)v;
	}
	void Set(T value) const
	{
		if (!IsCurrent()) return;
		m_table->SetNumber(m_slot, (float)value);
	}
	operator T() const { return Get(); }

private:
	ParamTable* m_table = nullptr;
	const ParamDecl* m_schema = nullptr; // the state it was bound for
	int m_slot = -1;
};
