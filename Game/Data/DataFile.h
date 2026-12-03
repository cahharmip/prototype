#pragma once
#include "DataProblems.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class ISectionReader;

// one kind of data file: its current version, the steps that convert older versions, and who reads which section.
//   Load: parse → "version" (missing = 1) → convert step by step up to the current version → each section to its
//   reader (a missing section is read as empty: its fields keep their defaults) → unknown keys are warnings.
//   A file newer than the game is read anyway (a warning): the keys this game knows are used, the rest ignored.
// Adding a section is a new reader and one AddSection line; adding a version is one AddConversion line. Neither
// changes DataFile.
class DataFile
{
public:
	using Conversion = std::function<void(nlohmann::json& root, DataProblems& problems)>;

	DataFile(std::string kind, int currentVersion) : m_kind(std::move(kind)), m_currentVersion(currentVersion) {}

	// fromVersion → fromVersion + 1; one per version, never changed once added
	void AddConversion(int fromVersion, Conversion conversion) { m_conversions.push_back({ fromVersion, std::move(conversion) }); }
	void AddSection(const std::string& name, ISectionReader* reader) { m_sections.push_back({ name, reader }); }
	// a file without sections: this reader gets the whole file (its "version" already read)
	void SetRootReader(ISectionReader* reader) { m_rootReader = reader; }

	// false = an error (logged with the warnings); the readers may have filled nothing or part
	bool Load(const std::string& path) const;
	bool LoadText(const std::string& text, const std::string& sourceName, DataProblems& problems) const;

	int CurrentVersion() const { return m_currentVersion; }
	const std::string& Kind() const { return m_kind; }

private:
	std::string m_kind;
	int m_currentVersion = 1;
	std::vector<std::pair<int, Conversion>> m_conversions;
	std::vector<std::pair<std::string, ISectionReader*>> m_sections;
	ISectionReader* m_rootReader = nullptr;
};
