#pragma once
#include <string>
#include <vector>
#include <type_traits>

enum class ParamType { Bool, Int, Float };

struct ParamDecl
{
	std::string id;
	std::string name;
	ParamType type = ParamType::Bool;
	float defaultValue = 0.0f;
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

	size_t GetSize() const { return m_values.size(); }
	float Number(int slot) const { return m_values[slot]; }
	void SetNumber(int slot, float value)
	{
		const ParamType t = (*m_schema)[slot].type;
		m_values[slot] = t == ParamType::Bool ? (value != 0.0f ? 1.0f : 0.0f) : t == ParamType::Int ? (float)(int)value : value;
	}
	const ParamDecl& Decl(int slot) const { return (*m_schema)[slot]; }
	const std::vector<ParamDecl>* GetSchema() const { return m_schema; }

private:
	const std::vector<ParamDecl>* m_schema = nullptr;
	std::vector<float> m_values;
};

template <class T> constexpr ParamType ParamTypeOf();
template <> constexpr ParamType ParamTypeOf<bool>() { return ParamType::Bool; }
template <> constexpr ParamType ParamTypeOf<int>() { return ParamType::Int; }
template <> constexpr ParamType ParamTypeOf<float>() { return ParamType::Float; }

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
		m_schema = schema.data();
	}
	bool IsBound() const { return m_table != nullptr; }
	bool IsCurrent() const { return m_table != nullptr && m_table->GetSchema() != nullptr && m_table->GetSchema()->data() == m_schema; }

	T Get() const
	{
		if (!IsCurrent()) return T{};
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
	const ParamDecl* m_schema = nullptr;
	int m_slot = -1;
};
