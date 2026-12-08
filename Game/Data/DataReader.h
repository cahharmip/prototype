#pragma once
#include "DataProblems.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <DirectXMath.h>
#include <string>
#include <vector>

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
	const std::string& GetWhere() const { return m_where; }
	DataProblems& GetProblems() { return m_problems; }

	void Number(const std::string& key, float& out, float min, float max);
	void Whole(const std::string& key, int& out, int min, int max);
	void Text(const std::string& key, std::string& out);
	void Flag(const std::string& key, bool& out);
	void Color(const std::string& key, DirectX::XMFLOAT4& out);
	void Color3(const std::string& key, DirectX::XMFLOAT3& out, float min, float max);
	DataReader Child(const std::string& key);
	std::vector<DataReader> Items(const std::string& key);
	std::vector<DataReader> GetItems();
	std::vector<std::string> GetKeys();

	void MarkRead(const std::string& key);
	void Finish();

private:
	const nlohmann::json* Find(const std::string& key);
	std::string PathOf(const std::string& key) const { return m_where.empty() ? key : m_where + "." + key; }

	const nlohmann::json* m_value = nullptr;
	std::string m_where;
	DataProblems& m_problems;
	std::vector<std::string> m_readKeys;
	bool m_isFinished = false;
};
