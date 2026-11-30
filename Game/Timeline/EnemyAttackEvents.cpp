#include "EnemyAttackEvents.h"
#include "../../Engine/Component/EventTimelineTrack.h"
#include "../../Engine/Core/JsonStrict.h"
#include <algorithm>
#include <fstream>

using nlohmann::json;
using JsonStrict::Strict;

namespace
{
	// the impacts the file names, each checked against the hits that exist; empty + problems = refused
	std::vector<std::string> ReadImpacts(const std::string& path, const std::string& actorId, const std::vector<std::string>& hitNames,
		const std::vector<std::string>& refused, std::vector<std::string>& problems)
	{
		json j;
		std::ifstream in(path);
		if (!in) { problems.push_back("cannot open the file"); return {}; }
		j = json::parse(in, nullptr, false);
		if (j.is_discarded() || !j.is_object()) { problems.push_back("not a valid JSON object"); return {}; }
		Strict s{ problems };
		// whose hits the file lists comes first: another actor's names are not this one's to check
		if (const json* a = s.Find(j, "actor", "file"))
		{
			if (!a->is_string() || a->get<std::string>().empty()) problems.push_back("file.actor must be the id of the actor whose hits it lists");
			else if (a->get<std::string>() != actorId) return {};
		}
		s.Keys(j, "file", { "version", "actor", "impacts" });
		int version = 0;
		s.Int(j, "version", version, 1, 1, "file");
		std::vector<std::string> impacts;
		const json* list = s.Find(j, "impacts", "file");
		if (list != nullptr && !list->is_array()) problems.push_back("impacts must be a list of \"<timeline>.<hit>\" names");
		else if (list != nullptr)
			for (const json& n : *list)
			{
				if (!n.is_string()) { problems.push_back("impacts: every entry must be text"); continue; }
				const std::string name = n.get<std::string>();
				// an attack whose timeline file was refused has no hits to check against; its refusal names the file
				if (std::find(refused.begin(), refused.end(), name.substr(0, name.find('.'))) != refused.end()) continue;
				if (std::find(hitNames.begin(), hitNames.end(), name) == hitNames.end())
					problems.push_back("impacts: no enemy hit \"" + name + "\" (a hit is \"<timeline>.<hit>\", e.g. attack_pattern3.slam)");
				else if (std::find(impacts.begin(), impacts.end(), name) != impacts.end())
					problems.push_back("impacts: \"" + name + "\" is listed twice");
				else impacts.push_back(name);
			}
		return problems.empty() ? impacts : std::vector<std::string>{};
	}
}

EnemyAttackEvents::Names EnemyAttackEvents::Attach(const std::string& path, const std::string& actorId,
	const std::vector<EnemyAttackSlowdown::Attack>& attacks, const Post& post, const std::string& only)
{
	std::vector<std::string> hitNames, refused;
	for (const EnemyAttackSlowdown::Attack& a : attacks)
	{
		if (a.refused) refused.push_back(a.timeline);
		for (const EnemyAttackSlowdown::Hit& h : a.hits) hitNames.push_back(a.timeline + "." + h.id);
	}
	std::vector<std::string> problems;
	const std::vector<std::string> impacts = ReadImpacts(path, actorId, hitNames, refused, problems);
	if (!problems.empty())
	{
		std::wstring msg = L"ENEMY ATTACK EVENTS REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, no EnemyImpact is posted; the other beats still are):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
	}

	Names names;
	for (const EnemyAttackSlowdown::Attack& attack : attacks)
	{
		if (attack.refused) continue; // it never plays an attack, so it has no beats
		if (!only.empty() && attack.timeline != only) continue;
		const std::string timeline = attack.timeline;
		attack.target->AddTrack(new EventTimelineTrack(0, 0, [post, timeline] { post("EnemyAttackStarted", timeline); }, nullptr));
		names.push_back({ "EnemyAttackStarted", timeline });
		std::vector<EnemyAttackSlowdown::Hit> hits = attack.hits;
		std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.colliderStart < b.colliderStart; });
		int windupStart = 0;
		for (const EnemyAttackSlowdown::Hit& hit : hits)
		{
			const std::string name = timeline + "." + hit.id;
			const bool impact = std::find(impacts.begin(), impacts.end(), name) != impacts.end();
			attack.target->AddTrack(new EventTimelineTrack(windupStart, windupStart, [post, name] { post("EnemyHitWindup", name); }, nullptr));
			attack.target->AddTrack(new EventTimelineTrack(hit.colliderStart, hit.colliderStart, [post, name, impact]
				{
					post("EnemyHitActive", name);
					if (impact) post("EnemyImpact", name);
				}, nullptr));
			names.push_back({ "EnemyHitWindup", name });
			names.push_back({ "EnemyHitActive", name });
			if (impact) names.push_back({ "EnemyImpact", name });
			windupStart = hit.colliderEnd;
		}
	}
	return names;
}
