#include "ArenaParts.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <fstream>

std::vector<std::string> LoadArenaHiddenParts(const std::string& path, std::vector<ArenaHiddenPart>& out)
{
	using nlohmann::json;
	std::vector<std::string> problems;
	std::vector<ArenaHiddenPart> parts;
	json j;
	if (std::ifstream in(path); !in) problems.push_back("cannot open the file");
	else if (j = json::parse(in, nullptr, false); j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
	else
	{
		for (auto it = j.begin(); it != j.end(); ++it)
			if (it.key() != "hiddenParts" && it.key() != "embers") problems.push_back("unknown key \"" + it.key() + "\""); // embers: EmberTuning reads them
		auto list = j.find("hiddenParts");
		if (list == j.end() || !list->is_array()) problems.push_back("hiddenParts must be a list");
		else for (size_t i = 0; i < list->size(); ++i)
		{
			const json& e = (*list)[i];
			const std::string where = "hiddenParts[" + std::to_string(i) + "]";
			if (!e.is_object()) { problems.push_back(where + " must be an object"); continue; }
			for (auto it = e.begin(); it != e.end(); ++it)
				if (it.key() != "name" && it.key() != "boxMinCm" && it.key() != "boxMaxCm") problems.push_back(where + ": unknown key \"" + it.key() + "\"");
			ArenaHiddenPart part;
			if (auto n = e.find("name"); n == e.end() || !n->is_string() || n->get<std::string>().empty()) problems.push_back(where + ".name must be a text");
			else part.name = n->get<std::string>();
			auto vec = [&](const char* key, DirectX::XMFLOAT3& v)
			{
				auto a = e.find(key);
				if (a == e.end() || !a->is_array() || a->size() != 3 || !(*a)[0].is_number() || !(*a)[1].is_number() || !(*a)[2].is_number())
				{
					problems.push_back(where + "." + key + " must be 3 numbers (model cm)");
					return false;
				}
				v = { (*a)[0].get<float>(), (*a)[1].get<float>(), (*a)[2].get<float>() };
				return true;
			};
			const bool minOk = vec("boxMinCm", part.boxMinCm), maxOk = vec("boxMaxCm", part.boxMaxCm); // both read: both reported
			const DirectX::XMFLOAT3& lo = part.boxMinCm; const DirectX::XMFLOAT3& hi = part.boxMaxCm;
			if (minOk && maxOk && (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z))
				problems.push_back(where + ": boxMinCm must be <= boxMaxCm on every axis");
			parts.push_back(part);
		}
	}
	if (problems.empty()) out = std::move(parts);
	return problems;
}
