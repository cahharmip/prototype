#pragma once
#include "DataProblems.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <DirectXMath.h>
#include <string>
#include <vector>

// reads one JSON value of a data file (a section, a list's item) into the caller's fields. For an object's keys:
//   missing key        the field keeps the value it had (its default)
//   wrong type         a warning, the field keeps its default
//   out of range       a warning, the value is clamped into range
//   unknown key        a warning when the reader finishes (an older game opening a newer tool's file)
// It finishes by itself when it goes out of scope; the keys it was asked for are the known ones, so no separate
// list of keys exists to keep in step.
class DataReader
{
public:
	DataReader(const nlohmann::json& value, std::string where, DataProblems& problems);
	~DataReader() { Finish(); }
	DataReader(DataReader&& other) noexcept;
	DataReader(const DataReader&) = delete;
	DataReader& operator=(const DataReader&) = delete;
	DataReader& operator=(DataReader&&) = delete;

	bool IsObject() const;
	bool Has(const std::string& key) const;
	const std::string& Where() const { return m_where; }
	DataProblems& Problems() { return m_problems; }

	void Number(const std::string& key, float& out, float min, float max);
	void Whole(const std::string& key, int& out, int min, int max);
	void Text(const std::string& key, std::string& out);
	void Flag(const std::string& key, bool& out);
	void Color(const std::string& key, DirectX::XMFLOAT4& out); // [r, g, b, a], each 0..1
	void Color3(const std::string& key, DirectX::XMFLOAT3& out, float min, float max); // [r, g, b]
	DataReader Child(const std::string& key);                    // an object; missing = an empty one
	std::vector<DataReader> Items(const std::string& key);       // a list's items; missing = none
	std::vector<DataReader> Items();                             // this value's items, when it is a list (a list section)
	std::vector<std::string> Keys();                             // an object's keys, in file order (each counts as read)

	void MarkRead(const std::string& key);
	void Finish(); // the unknown-key warnings, once

private:
	const nlohmann::json* Find(const std::string& key);
	std::string PathOf(const std::string& key) const { return m_where.empty() ? key : m_where + "." + key; }

	const nlohmann::json* m_value = nullptr;
	std::string m_where;
	DataProblems& m_problems;
	std::vector<std::string> m_readKeys;
	bool m_isFinished = false;
};
