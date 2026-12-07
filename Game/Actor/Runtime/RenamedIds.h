#pragma once
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <string>
#include <vector>

namespace RenamedIds
{
	struct Rename { const char* from; const char* to; };
	inline constexpr Rename kRenamed[] = {
		{ "badass", "rage" },
		{ "badassMode", "rageMode" },
		{ "badassActivating", "rageActivating" },
		{ "BadassStarted", "RageStarted" },
		{ "BadassModeChanged", "RageModeChanged" },
		{ "badass_burst", "rage_burst" },
		{ "badass_started", "rage_started" },
		{ "badass_over", "rage_over" },
		{ "badass_aura", "rage_aura" },
	};

	inline const char* NewName(const std::string& id)
	{
		for (const Rename& r : kRenamed) if (id == r.from) return r.to;
		return nullptr;
	}

	inline void Check(const nlohmann::json& j, std::vector<std::string>& problems, const std::string& where = "file")
	{
		auto meet = [&](const std::string& id, const std::string& at)
		{
			if (const char* now = NewName(id)) problems.push_back("renamed: \"" + id + "\" is now \"" + now + "\" (at " + at + ")");
		};
		if (j.is_object())
			for (auto it = j.begin(); it != j.end(); ++it)
			{
				const std::string at = where + "." + it.key();
				meet(it.key(), at);
				Check(it.value(), problems, at);
			}
		else if (j.is_array())
			for (size_t i = 0; i < j.size(); ++i) Check(j[i], problems, where + "[" + std::to_string(i) + "]");
		else if (j.is_string())
			meet(j.get<std::string>(), where);
	}
}
