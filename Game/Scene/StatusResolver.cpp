#include "StatusResolver.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include "../../Engine/Core/GameObject.h"
#include "../Actor/Runtime/Actor.h"
#include "../Actor/Runtime/ActorStats.h"
#include "../Actor/Runtime/RenamedIds.h"
#include "../GameObject/IAttacker.h"
#include "../GameObject/IHitReceiver.h"
#include "../Events/EventBus.h"
#include <algorithm>
#include <fstream>
#include <sstream>

using nlohmann::json;

namespace
{
	const char* kHitTypeNames[] = { "None", "Normal", "Absorbed", "Counter", "PerfectDodge" }; // HitType order
}

bool StatusResolver::Load(const std::string& path)
{
	m_loaded = false;
	std::vector<std::string> problems;
	std::ifstream f(path, std::ios::binary);
	json root;
	if (!f) problems.push_back("cannot open the file");
	else
	{
		std::stringstream ss;
		ss << f.rdbuf();
		root = json::parse(ss.str(), nullptr, false);
		if (root.is_discarded() || !root.is_object()) problems.push_back("not a valid JSON object");
		else RenamedIds::Check(root, problems);
	}

	std::vector<AttackRow> attacks;
	HitTypeRow hitTypes[5] = {};
	std::vector<EventDecl> verdicts;
	RageRow rage;
	if (problems.empty())
	{
		auto text = [&](const json& j, const char* key, std::string& out, const std::string& where)
		{
			auto it = j.find(key);
			if (it == j.end() || !it->is_string() || it->get<std::string>().empty()) { problems.push_back(where + ": \"" + key + "\" must be non-empty text"); return false; }
			out = it->get<std::string>();
			return true;
		};
		auto number = [&](const json& j, const char* key, float& out, const std::string& where)
		{
			auto it = j.find(key);
			if (it == j.end() || !it->is_number()) { problems.push_back(where + ": \"" + key + "\" must be a number"); return false; }
			out = it->get<float>();
			return true;
		};
		if (root.value("version", 0) != 1) problems.push_back("file: \"version\" must be 1");
		// "stats" names which stat ids hold hp, stagger ...; files written before the rename say "attributes"
		const char* statsKey = root.contains("stats") || !root.contains("attributes") ? "stats" : "attributes";
		auto statIds = root.find(statsKey);
		if (statIds == root.end() || !statIds->is_object()) problems.push_back("file: \"stats\" (which stat ids hold hp, stagger ...) is missing");
		else
		{
			text(*statIds, "hp", m_hp, statsKey);
			text(*statIds, "stagger", m_stagger, statsKey);
			text(*statIds, "staggerMax", m_staggerMax, statsKey);
			text(*statIds, "damageDealt", m_damageDealt, statsKey);
			text(*statIds, "damageTaken", m_damageTaken, statsKey);
		}
		auto list = root.find("attacks");
		if (list == root.end() || !list->is_array() || list->empty()) problems.push_back("file: \"attacks\" needs at least one row (tag \"*\" = any attack)");
		else
			for (size_t i = 0; i < list->size(); ++i)
			{
				const std::string w = "attacks[" + std::to_string(i) + "]";
				AttackRow row;
				// optional "breaksStagger": true / false (left out = false)
				if (auto b = (*list)[i].find("breaksStagger"); b != (*list)[i].end())
				{
					if (!b->is_boolean()) problems.push_back(w + ": \"breaksStagger\" must be true / false");
					else row.breaksStagger = b->get<bool>();
				}
				if (text((*list)[i], "tag", row.tag, w) & number((*list)[i], "damage", row.damage, w) & number((*list)[i], "stagger", row.stagger, w)) attacks.push_back(row);
			}
		auto types = root.find("hitTypes");
		if (types == root.end() || !types->is_object()) problems.push_back("file: \"hitTypes\" is missing");
		else
			for (int t = 1; t < 5; ++t)
			{
				auto it = types->find(kHitTypeNames[t]);
				const std::string w = std::string("hitTypes.") + kHitTypeNames[t];
				if (it == types->end() || !it->is_object()) { problems.push_back(w + " is missing"); continue; }
				number(*it, "damageScale", hitTypes[t].damageScale, w);
				auto s = it->find("addsStagger");
				if (s == it->end() || !s->is_boolean()) problems.push_back(w + ": \"addsStagger\" must be true / false");
				else hitTypes[t].addsStagger = s->get<bool>();
			}
		// "rage": { "stat", "onLanding": { per hit type }, "onTaken": { per hit type }, "onParry", "modeEffectTag",
		//           "modeBreaksStagger" }
		auto rj = root.find("rage");
		if (rj == root.end() || !rj->is_object()) problems.push_back("file: \"rage\" (the meter's gains, D-61) is missing");
		else
		{
			text(*rj, rj->contains("stat") || !rj->contains("attribute") ? "stat" : "attribute", rage.stat, "rage");
			text(*rj, "modeEffectTag", rage.modeEffectTag, "rage");
			number(*rj, "onParry", rage.onParry, "rage");
			auto breaks = rj->find("modeBreaksStagger");
			if (breaks == rj->end() || !breaks->is_boolean()) problems.push_back("rage: \"modeBreaksStagger\" must be true / false (does a hit from an attacker in the mode always break the stagger gauge)");
			else rage.modeBreaksStagger = breaks->get<bool>();
			for (const auto& [key, table] : { std::pair<const char*, float*>{ "onLanding", rage.onLanding }, { "onTaken", rage.onTaken } })
			{
				auto tj = rj->find(key);
				const std::string w = std::string("rage.") + key;
				if (tj == rj->end() || !tj->is_object()) { problems.push_back(w + " needs a gain per hit type (Normal Absorbed Counter PerfectDodge)"); continue; }
				for (int t = 1; t < 5; ++t)
				{
					number(*tj, kHitTypeNames[t], table[t], w);
					if (table[t] < 0.0f) problems.push_back(w + "." + kHitTypeNames[t] + " must be >= 0 (the meter only drains in its mode)");
				}
			}
		}
		auto events = root.find("verdictEvents");
		if (events == root.end() || !events->is_array()) problems.push_back("file: \"verdictEvents\" is missing");
		else
			for (size_t i = 0; i < events->size(); ++i)
			{
				const std::string w = "verdictEvents[" + std::to_string(i) + "]";
				const json& e = (*events)[i];
				EventDecl d;
				std::string lifetime, clock;
				if (!(text(e, "id", d.id, w) & text(e, "name", d.name, w) & text(e, "lifetime", lifetime, w) & text(e, "clock", clock, w))) continue;
				if (!ParseLifetime(lifetime, d.lifetime) || d.lifetime == EventLifetime::DurationFrames)
					problems.push_back(w + ": a verdict lives \"tick\" or \"untilConsumed\"");
				if (!ParseClock(clock, d.clock)) problems.push_back(w + ": \"clock\" must be real / world / owner");
				verdicts.push_back(d);
			}
		for (const char* id : { kDamaged, kDied, kStaggerBroke, kFlinched, kCountered, kCounterLanded, kPerfectDodged, kAbsorbed, kHitLanded })
		{
			bool found = false;
			for (const EventDecl& d : verdicts) found |= d.id == id;
			if (!found) problems.push_back(std::string("verdictEvents: \"") + id + "\" is missing (the resolver posts it)");
		}
	}

	if (!problems.empty())
	{
		std::wstring msg = L"STATUS REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) + L" problems, no damage is applied):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	m_attacks = attacks;
	for (int t = 0; t < 5; ++t) m_hitTypes[t] = hitTypes[t];
	m_verdicts = verdicts;
	m_rage = rage;
	m_draining.clear();
	m_loaded = true;
	return true;
}

bool StatusResolver::CheckActors(const std::vector<std::unique_ptr<ActorRuntime>>& actors)
{
	if (!m_loaded) return false;
	std::vector<std::string> problems;
	bool hasMeter = false, hasMode = false;
	for (const auto& actor : actors)
	{
		hasMeter |= actor->stats.Find(m_rage.stat) >= 0;
		for (const EffectDef& d : actor->effectDefs)
		{
			if (d.tag != m_rage.modeEffectTag) continue;
			hasMode = true;
			if (d.durationFrames <= 0)
				problems.push_back("rage.modeEffectTag \"" + m_rage.modeEffectTag + "\": " + actor->id + "'s effect " + d.id +
					" has no durationFrames (the meter drains with the mode's time left, so the mode needs a timer)");
		}
	}
	if (!hasMeter) problems.push_back("rage.stat \"" + m_rage.stat + "\" is no actor's stat");
	if (!hasMode) problems.push_back("rage.modeEffectTag \"" + m_rage.modeEffectTag + "\" is no actor's effect tag");
	if (problems.empty()) return true;
	std::wstring msg = L"STATUS REFUSED (checked against the actors, " + std::to_wstring(problems.size()) + L" problems, no damage is applied):\n";
	for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
	Debug::Log(msg);
	m_loaded = false;
	return false;
}

std::vector<std::string> StatusResolver::VerdictEventIds() const
{
	std::vector<std::string> ids;
	for (const EventDecl& d : m_verdicts) ids.push_back(d.id);
	return ids;
}

const StatusResolver::AttackRow* StatusResolver::FindAttack(const std::string& tag) const
{
	// the first row that matches, in file order: put exact tags before "enemy.*" before "*"
	for (const AttackRow& row : m_attacks)
	{
		if (row.tag == "*" || row.tag == tag) return &row;
		if (row.tag.size() > 1 && row.tag.back() == '*' && tag.compare(0, row.tag.size() - 1, row.tag, 0, row.tag.size() - 1) == 0) return &row;
	}
	return nullptr;
}

void StatusResolver::Post(GameObject* who, const char* eventId, const EventPayload& payload) const
{
	IHitReceiver* receiver = dynamic_cast<IHitReceiver*>(who);
	if (receiver == nullptr || receiver->Events() == nullptr) return;
	for (const EventDecl& d : m_verdicts)
		if (d.id == eventId) { receiver->Events()->Post(d.Make(payload)); return; }
}

void StatusResolver::Write(GameObject* body, ActorStats& attributes, int slot, float value, const StatWriteKey& key) const
{
	const float valueBefore = attributes.Value(slot);
	attributes.SetBase(key, slot, value);
	const float valueAfter = attributes.Value(slot);
	if (m_eventBus == nullptr || valueAfter == valueBefore) return;
	m_eventBus->Publish(BusEvent::Of(StatChanged{ body, attributes.GetStats()[slot].id, valueAfter, attributes.Max(slot) }));
}

bool StatusResolver::InMode(GameObject* body) const
{
	const IHitReceiver* r = dynamic_cast<const IHitReceiver*>(body);
	return r != nullptr && r->Effects() != nullptr && r->Effects()->HasTag(m_rage.modeEffectTag);
}

void StatusResolver::GainRage(GameObject* body, float amount, const StatWriteKey& key) const
{
	IHitReceiver* r = dynamic_cast<IHitReceiver*>(body);
	ActorStats* attrs = r != nullptr ? r->Stats() : nullptr;
	const int slot = attrs != nullptr ? attrs->Find(m_rage.stat) : -1;
	// in the mode the meter is its timer (DrainMeters): a hit must not stretch the mode it is paying for
	if (slot < 0 || amount <= 0.0f || InMode(body)) return;
	const bool wasFull = attrs->Base(slot) >= attrs->Max(slot);
	Write(body, *attrs, slot, attrs->Base(slot) + amount, key);
	if (!wasFull && attrs->Base(slot) >= attrs->Max(slot))
		Debug::Log(L"Status: " + Debug::ToWideString(r->ActorId()) + L" rage full (" + std::to_wstring((int)attrs->Max(slot)) + L")\n");
}

void StatusResolver::DrainMeters(const std::vector<GameObject*>& bodies)
{
	if (!m_loaded) return;
	const StatWriteKey key;
	for (GameObject* body : bodies)
	{
		IHitReceiver* r = dynamic_cast<IHitReceiver*>(body);
		ActorStats* attrs = r != nullptr ? r->Stats() : nullptr;
		const EffectSet* effects = r != nullptr ? r->Effects() : nullptr;
		const int slot = attrs != nullptr ? attrs->Find(m_rage.stat) : -1;
		if (slot < 0 || effects == nullptr) continue;
		const auto was = std::find(m_draining.begin(), m_draining.end(), body);
		// the mode's effect, if on: its time left is the meter (one rule, so the bar and the mode end on the same tick)
		float share = -1.0f;
		for (const EffectSet::Active& a : effects->ActiveEffects())
		{
			const EffectDef& d = (*effects->Defs())[a.def];
			if (d.tag == m_rage.modeEffectTag && d.durationFrames > 0) share = effects->FramesLeft(a.def) / (float)d.durationFrames;
		}
		if (share >= 0.0f)
		{
			Write(body, *attrs, slot, attrs->Max(slot) * share, key);
			if (was == m_draining.end()) m_draining.push_back(body);
		}
		else if (was != m_draining.end())
		{
			Write(body, *attrs, slot, 0.0f, key);
			m_draining.erase(was);
			Debug::Log(L"Status: " + Debug::ToWideString(r->ActorId()) + L" mode over (" + Debug::ToWideString(m_rage.modeEffectTag.c_str()) + L"), rage -> 0\n");
		}
	}
}

void StatusResolver::RefillHp(GameObject* body) const
{
	IHitReceiver* r = dynamic_cast<IHitReceiver*>(body);
	ActorStats* attrs = r != nullptr ? r->Stats() : nullptr;
	const int slot = attrs != nullptr ? attrs->Find(m_hp) : -1;
	if (slot < 0) return;
	Write(body, *attrs, slot, attrs->Max(slot), StatWriteKey());
	Debug::Log(L"Status: " + Debug::ToWideString(r->ActorId()) + L" hp refilled to " + std::to_wstring((int)attrs->Max(slot)) + L"\n");
}

std::vector<StatusResult> StatusResolver::Resolve(const std::vector<HitResult>& hits)
{
	std::vector<StatusResult> results;
	if (!m_loaded) return results;
	const StatWriteKey key;

	// 1. snapshot: hp before this tick, per victim (two hits on one victim: both computed from the same start)
	struct Snapshot { ActorStats* attrs; float hp; };
	std::vector<std::pair<GameObject*, Snapshot>> snapshots;
	for (const HitResult& hit : hits)
	{
		IHitReceiver* victim = dynamic_cast<IHitReceiver*>(hit.victim);
		if (hit.type == HitType::None || victim == nullptr || victim->Stats() == nullptr) continue;
		bool known = false;
		for (auto& s : snapshots) known |= s.first == hit.victim;
		if (!known) snapshots.push_back({ hit.victim, { victim->Stats(), victim->Stats()->ValueOr(m_hp, 0.0f) } });
	}

	for (const HitResult& hit : hits)
	{
		IHitReceiver* victim = dynamic_cast<IHitReceiver*>(hit.victim);
		if (hit.type == HitType::None || victim == nullptr || victim->Stats() == nullptr) continue;
		ActorStats& attrs = *victim->Stats();
		StatusResult result;
		result.attacker = hit.attacker;
		result.victim = hit.victim;
		result.type = hit.type;

		// 3. damage: attack data x hit type x modifiers (attributes with the effects on them; missing = 1)
		const IAttacker* attacker = dynamic_cast<const IAttacker*>(hit.attacker);
		const AttackRow* attack = FindAttack(attacker != nullptr ? attacker->AttackTag() : std::string("unknown"));
		const HitTypeRow& type = m_hitTypes[(int)hit.type];
		IHitReceiver* attackerBody = dynamic_cast<IHitReceiver*>(hit.attacker);
		const float dealt = attackerBody != nullptr && attackerBody->Stats() != nullptr ? attackerBody->Stats()->ValueOr(m_damageDealt, 1.0f) : 1.0f;
		result.damage = attack != nullptr ? attack->damage * type.damageScale * dealt * attrs.ValueOr(m_damageTaken, 1.0f) : 0.0f;

		// 4. apply
		for (auto& s : snapshots) if (s.first == hit.victim) result.hpBefore = s.second.hp;
		const int hpSlot = attrs.Find(m_hp);
		const float hpJustBefore = hpSlot >= 0 ? attrs.Value(hpSlot) : 0.0f; // a second hit on a dead victim is no second death
		if (hpSlot >= 0 && result.damage > 0.0f) Write(hit.victim, attrs, hpSlot, attrs.Base(hpSlot) - result.damage, key);
		result.hpAfter = hpSlot >= 0 ? attrs.Value(hpSlot) : 0.0f;

		// stagger: only a hit type that adds it, only on a victim not already reacting (its classification); an
		// attacker in the mode breaks it even then, because in the mode every blow is meant to hurt again
		const int staggerSlot = attrs.Find(m_stagger);
		// the attacker's mode, or an attack that always breaks it (a Fury strike), staggers even a victim already reacting
		const bool modeBreaks = (m_rage.modeBreaksStagger && InMode(hit.attacker)) || (attack != nullptr && attack->breaksStagger);
		if (type.addsStagger && (hit.staggerable || modeBreaks) && staggerSlot >= 0 && attack != nullptr)
		{
			const float next = attrs.Base(staggerSlot) + attack->stagger;
			const float limit = attrs.ValueOr(m_staggerMax, attrs.Max(staggerSlot));
			// 5. flags
			if (next >= limit || modeBreaks) { result.staggerBroke = true; Write(hit.victim, attrs, staggerSlot, 0.0f, key); }
			else { result.flinched = true; Write(hit.victim, attrs, staggerSlot, next, key); }
		}
		result.died = hpSlot >= 0 && hpJustBefore > 0.0f && result.hpAfter <= 0.0f;
		result.phaseEnded = result.died && victim->PhasesLeft() > 0;

		// 6. verdict events
		const EventPayload toVictim{ hit.attacker, hit.victim, victim->BodyCenter(), result.damage };
		const EventPayload toAttacker{ hit.victim, hit.attacker, victim->BodyCenter(), result.damage };
		if (result.damage > 0.0f) Post(hit.victim, kDamaged, toVictim);
		if (result.died) Post(hit.victim, kDied, toVictim);
		if (result.staggerBroke) Post(hit.victim, kStaggerBroke, toVictim);
		if (result.flinched) Post(hit.victim, kFlinched, toVictim);
		switch (hit.type)
		{
		case HitType::Counter: Post(hit.victim, kCountered, toVictim); Post(hit.attacker, kCounterLanded, toAttacker); break;
		case HitType::PerfectDodge: Post(hit.victim, kPerfectDodged, toVictim); break;
		case HitType::Absorbed: Post(hit.victim, kAbsorbed, toVictim); break;
		case HitType::Normal: Post(hit.attacker, kHitLanded, toAttacker); break;
		default: break;
		}

		// 7. rage (D-61): landing it and taking it both fill the meter; a body without the attribute gains nothing
		GainRage(hit.attacker, m_rage.onLanding[(int)hit.type], key);
		GainRage(hit.victim, m_rage.onTaken[(int)hit.type], key);
		results.push_back(result);
	}
	return results;
}
