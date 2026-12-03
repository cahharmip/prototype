#include "DataFile.h"
#include "DataReader.h"
#include "ISectionReader.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <fstream>
#include <sstream>

using nlohmann::json;

bool DataFile::Load(const std::string& path) const
{
	DataProblems problems;
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		problems.Error("cannot open the file");
		problems.Log(path);
		return false;
	}
	std::stringstream text;
	text << file.rdbuf();
	const bool isLoaded = LoadText(text.str(), path, problems);
	problems.Log(path);
	return isLoaded;
}

bool DataFile::LoadText(const std::string& text, const std::string& sourceName, DataProblems& problems) const
{
	json root = json::parse(text, nullptr, false);
	if (root.is_discarded() || !root.is_object())
	{
		problems.Error(sourceName + " is not a JSON object");
		return false;
	}

	int version = 1;
	const auto versionEntry = root.find("version");
	if (versionEntry != root.end())
	{
		if (versionEntry->is_number_integer() && versionEntry->get<int>() >= 1) version = versionEntry->get<int>();
		else problems.Warn("version = " + versionEntry->dump() + " is not a version (1, 2, ...): read as 1");
	}

	if (version > m_currentVersion)
		problems.Warn("version " + std::to_string(version) + " is newer than this game's " + m_kind + " (" + std::to_string(m_currentVersion) + "): the keys it knows are read, the rest ignored");
	for (int step = version; step < m_currentVersion; ++step)
	{
		const Conversion* conversion = nullptr;
		for (const auto& [fromVersion, candidate] : m_conversions) if (fromVersion == step) conversion = &candidate;
		if (conversion == nullptr)
		{
			problems.Error("no conversion from " + m_kind + " version " + std::to_string(step) + " to " + std::to_string(step + 1));
			return false;
		}
		(*conversion)(root, problems);
		root["version"] = step + 1;
	}

	DataReader rootReader(root, "", problems);
	rootReader.MarkRead("version");
	if (m_rootReader != nullptr) m_rootReader->Read(rootReader);
	const json emptySection = json::object();
	for (const auto& [name, reader] : m_sections)
	{
		rootReader.MarkRead(name);
		const auto found = root.find(name);
		DataReader section(found != root.end() ? *found : emptySection, name, problems);
		reader->Read(section);
	}
	return true;
}
