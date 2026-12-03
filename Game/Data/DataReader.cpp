#include "DataReader.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <algorithm>
#include <cstdio>

using nlohmann::json;

namespace
{
	const json& EmptyObject()
	{
		static const json empty = json::object();
		return empty;
	}

	std::string Format(float number)
	{
		char text[32];
		snprintf(text, sizeof(text), "%g", number);
		return text;
	}
}

DataReader::DataReader(const json& value, std::string where, DataProblems& problems)
	: m_value(&value), m_where(std::move(where)), m_problems(problems)
{
}

DataReader::DataReader(DataReader&& other) noexcept
	: m_value(other.m_value), m_where(std::move(other.m_where)), m_problems(other.m_problems),
	m_readKeys(std::move(other.m_readKeys)), m_isFinished(other.m_isFinished)
{
	other.m_isFinished = true; // the moved-from reader has nothing left to warn about
}

bool DataReader::IsObject() const
{
	return m_value->is_object();
}

bool DataReader::Has(const std::string& key) const
{
	return m_value->is_object() && m_value->contains(key);
}

const json* DataReader::Find(const std::string& key)
{
	MarkRead(key);
	if (!m_value->is_object()) return nullptr;
	auto found = m_value->find(key);
	return found == m_value->end() ? nullptr : &*found;
}

void DataReader::MarkRead(const std::string& key)
{
	if (std::find(m_readKeys.begin(), m_readKeys.end(), key) == m_readKeys.end()) m_readKeys.push_back(key);
}

void DataReader::Number(const std::string& key, float& out, float min, float max)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	if (!value->is_number()) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not a number: kept " + Format(out)); return; }
	const float number = value->get<float>();
	out = std::clamp(number, min, max);
	if (out != number) m_problems.Warn(PathOf(key) + " = " + Format(number) + " is outside " + Format(min) + " .. " + Format(max) + ": used " + Format(out));
}

void DataReader::Whole(const std::string& key, int& out, int min, int max)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	if (!value->is_number_integer()) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not a whole number: kept " + std::to_string(out)); return; }
	const int number = value->get<int>();
	out = std::clamp(number, min, max);
	if (out != number) m_problems.Warn(PathOf(key) + " = " + std::to_string(number) + " is outside " + std::to_string(min) + " .. " + std::to_string(max) + ": used " + std::to_string(out));
}

void DataReader::Text(const std::string& key, std::string& out)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	if (!value->is_string()) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not text: kept \"" + out + "\""); return; }
	out = value->get<std::string>();
}

void DataReader::Flag(const std::string& key, bool& out)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	if (!value->is_boolean()) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not true / false: kept " + (out ? "true" : "false")); return; }
	out = value->get<bool>();
}

void DataReader::Color(const std::string& key, DirectX::XMFLOAT4& out)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	bool isColor = value->is_array() && value->size() == 4;
	if (isColor) for (const json& channel : *value) isColor &= channel.is_number();
	if (!isColor) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not [r, g, b, a]: kept the default"); return; }
	float channels[4] = {};
	bool wasClamped = false;
	for (size_t index = 0; index < 4; ++index)
	{
		const float channel = (*value)[index].get<float>();
		channels[index] = std::clamp(channel, 0.0f, 1.0f);
		wasClamped |= channels[index] != channel;
	}
	out = { channels[0], channels[1], channels[2], channels[3] };
	if (wasClamped) m_problems.Warn(PathOf(key) + " = " + value->dump() + ": each channel is 0 .. 1, clamped");
}

void DataReader::Color3(const std::string& key, DirectX::XMFLOAT3& out, float min, float max)
{
	const json* value = Find(key);
	if (value == nullptr) return;
	bool isColor = value->is_array() && value->size() == 3;
	if (isColor) for (const json& channel : *value) isColor &= channel.is_number();
	if (!isColor) { m_problems.Warn(PathOf(key) + " = " + value->dump() + " is not [r, g, b]: kept the default"); return; }
	float channels[3] = {};
	bool wasClamped = false;
	for (size_t index = 0; index < 3; ++index)
	{
		const float channel = (*value)[index].get<float>();
		channels[index] = std::clamp(channel, min, max);
		wasClamped |= channels[index] != channel;
	}
	out = { channels[0], channels[1], channels[2] };
	if (wasClamped) m_problems.Warn(PathOf(key) + " = " + value->dump() + ": each channel is " + Format(min) + " .. " + Format(max) + ", clamped");
}

std::vector<std::string> DataReader::Keys()
{
	std::vector<std::string> keys;
	if (!m_value->is_object()) return keys;
	for (auto entry = m_value->begin(); entry != m_value->end(); ++entry)
	{
		keys.push_back(entry.key());
		MarkRead(entry.key());
	}
	return keys;
}

DataReader DataReader::Child(const std::string& key)
{
	const json* value = Find(key);
	if (value != nullptr && !value->is_object())
	{
		m_problems.Warn(PathOf(key) + " is not an object: its defaults are used");
		value = nullptr;
	}
	return DataReader(value != nullptr ? *value : EmptyObject(), PathOf(key), m_problems);
}

std::vector<DataReader> DataReader::Items(const std::string& key)
{
	std::vector<DataReader> items;
	const json* value = Find(key);
	if (value == nullptr) return items;
	if (!value->is_array()) { m_problems.Warn(PathOf(key) + " is not a list: ignored"); return items; }
	items.reserve(value->size());
	for (size_t index = 0; index < value->size(); ++index)
		items.emplace_back((*value)[index], PathOf(key) + "[" + std::to_string(index) + "]", m_problems);
	return items;
}

std::vector<DataReader> DataReader::Items()
{
	std::vector<DataReader> items;
	if (m_value->is_object() && m_value->empty()) return items; // a missing list section
	if (!m_value->is_array()) { m_problems.Warn(m_where + " is not a list: ignored"); m_isFinished = true; return items; }
	items.reserve(m_value->size());
	for (size_t index = 0; index < m_value->size(); ++index)
		items.emplace_back((*m_value)[index], m_where + "[" + std::to_string(index) + "]", m_problems);
	return items;
}

void DataReader::Finish()
{
	if (m_isFinished) return;
	m_isFinished = true;
	if (!m_value->is_object()) return;
	for (auto entry = m_value->begin(); entry != m_value->end(); ++entry)
		if (std::find(m_readKeys.begin(), m_readKeys.end(), entry.key()) == m_readKeys.end())
			m_problems.Warn(PathOf(entry.key()) + ": unknown key, ignored");
}
