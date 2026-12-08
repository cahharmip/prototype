#pragma once
#include "DataProblems.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class ISectionReader;

class DataFile
{
public:
	using Conversion = std::function<void(nlohmann::json& root, DataProblems& problems)>;

	DataFile(std::string kind, int currentVersion) : m_kind(std::move(kind)), m_currentVersion(currentVersion) {}

	void AddConversion(int fromVersion, Conversion conversion) { m_conversions.push_back({ fromVersion, std::move(conversion) }); }
	void AddSection(const std::string& name, ISectionReader* reader) { m_sections.push_back({ name, reader }); }
	void SetRootReader(ISectionReader* reader) { m_rootReader = reader; }

	bool Load(const std::string& path) const;
	bool LoadText(const std::string& text, const std::string& sourceName, DataProblems& problems) const;

	int GetCurrentVersion() const { return m_currentVersion; }
	const std::string& GetKind() const { return m_kind; }

private:
	std::string m_kind;
	int m_currentVersion = 1;
	std::vector<std::pair<int, Conversion>> m_conversions;
	std::vector<std::pair<std::string, ISectionReader*>> m_sections;
	ISectionReader* m_rootReader = nullptr;
};
