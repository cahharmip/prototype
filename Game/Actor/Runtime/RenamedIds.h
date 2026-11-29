#pragma once
#include "../../../Engine/Library/nlohmann/json.hpp"
#include <string>
#include <vector>

// Ids the data used to have and no longer has. A file still using one is refused with the new name in the
// message, never loaded: an old file can be self-consistent (it declares "badassMode" and refers to it), and
// then nothing else would notice it until the mode silently fails to drain or show. Matched against every object
// key and every string value of a parsed file, so a loader needs one call and no list of where ids may sit.
// Display names ("Badass Mode" with a space) are never ids, so they never match.
namespace RenamedIds
{
	struct Rename { const char* from; const char* to; };
	inline constexpr Rename kRenamed[] = {
		{ "badass", "rage" },                         // the input action, the mode effect's tag, its screen look
		{ "badassMode", "rageMode" },                 // the mode effect
		{ "badassActivating", "rageActivating" },     // the activation state
		{ "BadassStarted", "RageStarted" },           // the activation's release event
		{ "BadassModeChanged", "RageModeChanged" },   // the mode effect's announce event
		{ "badass_burst", "rage_burst" },             // the release burst VFX
		{ "badass_started", "rage_started" },         // the Director's cue rows
		{ "badass_over", "rage_over" },
		{ "badass_aura", "rage_aura" },
	};

	inline const char* NewName(const std::string& id)
	{
		for (const Rename& r : kRenamed) if (id == r.from) return r.to;
		return nullptr;
	}

	// one problem line per old id met: `renamed: "badassMode" is now "rageMode" (at file.effects[1].id)`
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
