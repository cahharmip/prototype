#include "ScenarioDirector.h"
#include "../Actor/Body/GroundSlam.h"
#include "../Cutscene/CutscenePlayer.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Core/TimestepConfig.h"
#include "../../Engine/Core/GameTime.h"
#include "../../Engine/Core/Sound.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../Actor/Runtime/Effects.h"
#include "../Actor/Runtime/RenamedIds.h"
#include "../Camera/MainCamera.h"
#include "BodyAura.h"
#include "../GameObject/HitMotion.h"
#include "../GameObject/HitWeight.h"
#include "../GameObject/IAttacker.h"
#include "../GameObject/IHitReceiver.h"
#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <unordered_set>

using nlohmann::json;

namespace
{
	const char* kHitTypeNames[] = { "None", "Normal", "Absorbed", "Counter", "PerfectDodge" };
	const char* kWeightNames[] = { "Light", "Medium", "Heavy", "Counter", "Finisher" };

	struct ActionSpec
	{
		const char* name;
		std::initializer_list<const char*> numbers;
		std::initializer_list<const char*> texts;
		bool forHits;
		bool forSignals;
	};
	const ActionSpec kActions[] = {
		{ "time.HitStop", { "frames" }, {}, true, true },
		{ "sequence.Counter", { "knockbackDistance", "knockbackSeconds" }, {}, true, false },
		{ "sequence.PerfectDodge", {}, {}, true, false },
		{ "motion.Pushback", { "distance", "sideDistance", "seconds" }, {}, true, false },
		{ "camera.Shake", { "seconds", "amplitude", "sustain", "rampIn" }, {}, true, true },
		{ "camera.KickSideways", { "amount", "sideSign" }, {}, true, false },
		{ "camera.Kick", {}, { "kick" }, true, true },
		{ "camera.Frame", {}, { "profile" }, true, true },
		{ "camera.Release", {}, { "profile" }, true, true },
		{ "sparks.Burst", { "count", "speed", "speedMinShare", "spread", "length" }, {}, true, false },
		{ "sparks.KneePressure", { "scale", "jetCount", "ringCount", "bodyRingBack" }, {}, true, false },
		{ "vfx.PlayHit", {}, { "weight" }, true, false },
		{ "vfx.PlaySplash", { "swingDegrees", "liftDegrees", "screenSideways" }, { "weight" }, true, false },
		{ "vfx.PlayAtEvent", { "offsetY" }, { "effect" }, false, true },
		{ "sparks.SlamRing", {}, {}, false, true },
		{ "sound.Play", {}, { "file" }, true, true },
		{ "target.FreezeForFury", {}, {}, false, true },
		{ "target.EndFuryFreeze", {}, {}, false, true },
		{ "time.WorldSlow", { "scale" }, {}, false, true },
		{ "time.WorldNormal", {}, {}, false, true },
		{ "screenFx.Play", {}, { "profile", "length" }, true, true },
		{ "screenFx.Stop", {}, { "profile" }, true, true },
		{ "screenFx.PlayHurtFlash", {}, {}, true, true },
		{ "aura.Follow", {}, { "profile" }, false, true },
		{ "vfx.PlayAtSource", { "offsetY" }, { "effect" }, false, true },
		{ "cutscene.Play", {}, { "cutscene" }, true, true },
	};
	const ActionSpec* FindSpec(const std::string& action)
	{
		for (const ActionSpec& s : kActions) if (action == s.name) return &s;
		return nullptr;
	}
	bool TagMatches(const std::string& pattern, const std::string& tag)
	{
		if (pattern.empty() || pattern == "*") return true;
		if (pattern.back() == '*') return tag.compare(0, pattern.size() - 1, pattern, 0, pattern.size() - 1) == 0;
		return pattern == tag;
	}
	DirectX::XMFLOAT3 FlatDirection(DirectX::XMFLOAT3 from, DirectX::XMFLOAT3 to)
	{
		const float dx = to.x - from.x, dz = to.z - from.z, len = sqrtf(dx * dx + dz * dz);
		return len > FLT_EPSILON ? DirectX::XMFLOAT3{ dx / len, 0.0f, dz / len } : DirectX::XMFLOAT3{ 0.0f, 0.0f, 1.0f };
	}
	DirectX::XMFLOAT3 PushDirection(DirectX::XMFLOAT3 hitDirection, const GameObject* attacker, const GameObject* victim)
	{
		if (hitDirection.x != 0.0f || hitDirection.z != 0.0f) return hitDirection;
		return FlatDirection(attacker->transform->GetPosition(), victim->transform->GetPosition());
	}
}

float ScenarioDirector::DirectorAction::Num(const char* key) const
{
	for (const auto& [k, v] : numbers) if (k == key) return v;
	return 0.0f;
}

const std::string& ScenarioDirector::DirectorAction::Text(const char* key) const
{
	static const std::string none;
	for (const auto& [k, v] : texts) if (k == key) return v;
	return none;
}

bool ScenarioDirector::Load(const std::string& path)
{
	m_path = path;
	m_loaded = false;
	std::vector<std::string> problems;
	json root;
	{
		std::ifstream f(path, std::ios::binary);
		if (!f) problems.push_back("cannot open the file");
		else
		{
			std::stringstream ss;
			ss << f.rdbuf();
			root = json::parse(ss.str(), nullptr, false);
			if (root.is_discarded() || !root.is_object()) problems.push_back("not a valid JSON object");
			else RenamedIds::Check(root, problems);
		}
	}
	Slow slow;
	Contact contact;
	std::vector<Cue> cues;
	std::vector<std::string> skipped;
	auto number = [&](const json& j, const char* key, float& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end() || !it->is_number()) { problems.push_back(where + ": \"" + key + "\" must be a number"); return false; }
		out = it->get<float>();
		return true;
	};
	if (problems.empty())
	{
		if (root.value("version", 0) != 1) problems.push_back("file: \"version\" must be 1");
		const json& s = JsonUtil::Section(root, "slowMotion");
		number(s, "scale", slow.scale, "slowMotion");
		number(s, "seconds", slow.seconds, "slowMotion");
		number(s, "releaseSeconds", slow.releaseSeconds, "slowMotion");
		if (slow.scale <= 0.0f || slow.scale > 1.0f) problems.push_back("slowMotion.scale must be in (0, 1]");
		if (slow.releaseSeconds <= 0.0f) problems.push_back("slowMotion.releaseSeconds must be > 0 (real seconds)");
		const json& c = JsonUtil::Section(root, "contact");
		number(c, "along", contact.along, "contact");
		number(c, "height", contact.height, "contact");

		auto list = root.find("cues");
		if (list == root.end() || !list->is_array()) problems.push_back("file: \"cues\" must be a list");
		else
			for (size_t i = 0; i < list->size(); ++i)
			{
				const json& cj = (*list)[i];
				std::string where = "cues[" + std::to_string(i) + "]";
				Cue cue;
				if (!cj.is_object()) { problems.push_back(where + ": must be an object"); continue; }
				cue.id = cj.value("id", std::string());
				cue.name = cj.value("name", std::string());
				if (cue.id.empty() || cue.name.empty()) problems.push_back(where + ": needs an \"id\" and a \"name\"");
				where += " (" + cue.id + ")";
				for (const Cue& other : cues) if (other.id == cue.id && !cue.id.empty()) problems.push_back(where + ": the id is used twice");
				const json& w = JsonUtil::Section(cj, "when");
				for (auto it = w.begin(); it != w.end(); ++it)
				{
					const std::string& k = it.key();
					if (k == "value")
					{
						if (!it->is_number()) { problems.push_back(where + ".when.value must be a number (the signal's value)"); continue; }
						cue.hasValue = true;
						cue.value = it->get<float>();
						continue;
					}
					if (k == "victimEffects")
					{
						if (!it->is_array()) { problems.push_back(where + ".when.victimEffects must be a list of effect tags"); continue; }
						for (const json& e : *it) if (e.is_string()) cue.victimEffects.push_back(e.get<std::string>());
						continue;
					}
					if (!it->is_string()) { problems.push_back(where + ".when." + k + " must be text"); continue; }
					const std::string v = it->get<std::string>();
					if (k == "hitType")
					{
						int t = 1;
						while (t < 5 && v != kHitTypeNames[t]) ++t;
						if (t == 5) problems.push_back(where + ": unknown hitType \"" + v + "\" (Normal Absorbed Counter PerfectDodge)");
						else cue.hitType = (HitType)t;
					}
					else if (k == "attackTag") cue.attackTag = v;
					else if (k == "victimState") cue.victimState = v;
					else if (k == "victimActor") cue.victimActor = v;
					else if (k == "damage")
					{
						if (v != "died" && v != "phaseEnded" && v != "staggerBroke" && v != "flinched" && v != "hpLost")
							problems.push_back(where + ": damage must be died / phaseEnded / staggerBroke / flinched / hpLost");
						cue.damage = v;
					}
					else if (k == "signal") cue.signal = v;
					else if (k == "name") cue.signalName = v;
					else problems.push_back(where + ": unknown \"when\" key \"" + k + "\"");
				}
				const bool isSignal = !cue.signal.empty();
				const bool hitColumns = cue.hitType != HitType::None || !cue.attackTag.empty() || !cue.victimState.empty() ||
					!cue.victimActor.empty() || !cue.victimEffects.empty() || !cue.damage.empty();
				if (cue.hasValue && !isSignal) problems.push_back(where + ": \"value\" belongs to an signal row (the signal's number)");
				if (!cue.signalName.empty() && !isSignal) problems.push_back(where + ": \"name\" belongs to an signal row (the signal's name)");
				else if (!cue.signalName.empty() &&
					std::none_of(m_signalNames.begin(), m_signalNames.end(), [&](const auto& n) { return n.first == cue.signal && !n.second.empty() && TagMatches(cue.signalName, n.second); }) &&
					std::find(m_refusedSources.begin(), m_refusedSources.end(), cue.signalName.substr(0, cue.signalName.find('.'))) != m_refusedSources.end())
					skipped.push_back(cue.id + " (" + cue.signalName + ")");
				else if (!cue.signalName.empty() &&
					std::none_of(m_signalNames.begin(), m_signalNames.end(), [&](const auto& n) { return n.first == cue.signal && !n.second.empty() && TagMatches(cue.signalName, n.second); }))
					problems.push_back(where + ": no " + cue.signal + " is ever named \"" + cue.signalName + "\"" +
						(std::any_of(m_signalNames.begin(), m_signalNames.end(), [&](const auto& n) { return n.first == cue.signal && !n.second.empty(); })
							? " (a typo? the names are \"<timeline>\" or \"<timeline>.<hit>\", e.g. attack_pattern3.slam)" : " (that signal carries no name)"));
				if (isSignal && hitColumns) problems.push_back(where + ": an signal row names no hit column (hitType, attackTag, victimState, victimActor, victimEffects, damage)");
				if (!isSignal && !hitColumns) problems.push_back(where + ": \"when\" needs an signal, or at least one hit column (hitType, attackTag, victimState, victimActor, victimEffects, damage)");
				if (auto also = cj.find("also"); also != cj.end())
				{
					if (!also->is_boolean()) problems.push_back(where + ": \"also\" must be true / false");
					else cue.also = also->get<bool>();
				}
				for (auto it = cj.begin(); it != cj.end(); ++it)
					if (it.key() != "id" && it.key() != "name" && it.key() != "when" && it.key() != "do" && it.key() != "also")
						problems.push_back(where + ": unknown key \"" + it.key() + "\" (id, name, also, when, do)");
				auto actions = cj.find("do");
				if (actions == cj.end() || !actions->is_array() || actions->empty()) { problems.push_back(where + ": \"do\" needs at least one action"); continue; }
				bool slowStarted = false;
				for (size_t vi = 0; vi < actions->size(); ++vi)
				{
					const json& vj = (*actions)[vi];
					const std::string vw = where + ".do[" + std::to_string(vi) + "]";
					DirectorAction action;
					action.name = vj.is_object() ? vj.value("action", std::string()) : std::string();
					const ActionSpec* spec = FindSpec(action.name);
					if (spec == nullptr) { problems.push_back(vw + ": unknown action \"" + action.name + "\""); continue; }
					if (isSignal ? !spec->forSignals : !spec->forHits)
						problems.push_back(vw + ": \"" + action.name + (isSignal ? "\" needs a hit (attacker + victim)" : "\" needs an inbox signal"));
					for (const char* n : spec->numbers)
					{
						float x = 0.0f;
						if (number(vj, n, x, vw)) action.numbers.push_back({ n, x });
					}
					for (const char* t : spec->texts)
					{
						auto it = vj.find(t);
						if (it == vj.end() || !it->is_string()) problems.push_back(vw + ": \"" + t + "\" must be text");
						else action.texts.push_back({ t, it->get<std::string>() });
					}
					for (auto it = vj.begin(); it != vj.end(); ++it)
					{
						bool known = it.key() == "action";
						for (const char* n : spec->numbers) known |= it.key() == n;
						for (const char* t : spec->texts) known |= it.key() == t;
						if (!known) problems.push_back(vw + ": \"" + action.name + "\" has no \"" + it.key() + "\"");
					}
					slowStarted |= action.name == "sequence.Counter" || action.name == "sequence.PerfectDodge";
					if (action.name.rfind("screenFx.", 0) == 0 && m_screen == nullptr)
						problems.push_back(vw + ": \"" + action.name + "\" needs the screen receiver, and none is attached (SetScreenFx before Load)");
					if (action.name == "screenFx.Play" || action.name == "screenFx.Stop")
					{
						const std::string& profile = action.Text("profile");
						if (m_screen != nullptr && !m_screen->HasProfile(profile))
							problems.push_back(vw + ": no screen profile \"" + profile + "\" (fight.json screenProfiles)");
					}
					if (action.name == "screenFx.Play")
					{
						const std::string& length = action.Text("length");
						if (length != "slowMotion" && length != "untilStop") problems.push_back(vw + ": length must be slowMotion / untilStop");
						else if (length == "slowMotion" && !slowStarted) problems.push_back(vw + ": length slowMotion needs a sequence.Counter / sequence.PerfectDodge before it in this cue");
					}
					if (action.name == "aura.Follow")
					{
						if (m_aura == nullptr) problems.push_back(vw + ": \"aura.Follow\" needs the aura receiver, and none is attached (SetAura before Load)");
						else if (!m_aura->HasProfile(action.Text("profile"))) problems.push_back(vw + ": no aura profile \"" + action.Text("profile") + "\" (aura.json)");
					}
					if (action.name == "cutscene.Play")
					{
						if (m_cutscenes == nullptr) problems.push_back(vw + ": \"cutscene.Play\" needs the cutscene player, and none is attached (SetCutscenes before Load)");
						else if (!m_cutscenes->Has(action.Text("cutscene"))) problems.push_back(vw + ": no cutscene \"" + action.Text("cutscene") + "\" (Game/Assets/Cutscenes/)");
					}
					if (action.name == "vfx.PlayAtSource" && m_vfx != nullptr && !m_vfx->Has(action.Text("effect")))
						problems.push_back(vw + ": no VFX effect \"" + action.Text("effect") + "\"");
					if (action.name == "camera.Kick" && m_camera != nullptr && m_camera->TuningLoaded() && !m_camera->HasKick(action.Text("kick")))
						problems.push_back(vw + ": no camera kick \"" + action.Text("kick") + "\" (camera.json kicks)");
					if ((action.name == "camera.Frame" || action.name == "camera.Release") && m_camera != nullptr && m_camera->TuningLoaded() && !m_camera->HasFramingProfile(action.Text("profile")))
						problems.push_back(vw + ": no camera framing profile \"" + action.Text("profile") + "\" (camera.json framingProfiles)");
					if (action.name == "vfx.PlayHit" || action.name == "vfx.PlaySplash")
					{
						const std::string& wname = action.Text("weight");
						if (std::none_of(std::begin(kWeightNames), std::end(kWeightNames), [&](const char* n) { return wname == n; }))
							problems.push_back(vw + ": weight must be Light / Medium / Heavy / Counter / Finisher");
					}
					if (action.name == "vfx.PlaySplash")
					{
						const float swing = action.Num("swingDegrees"), lift = action.Num("liftDegrees");
						if (!(swing >= -kSplashSwingMaxDeg && swing <= kSplashSwingMaxDeg))
							problems.push_back(vw + ": swingDegrees must be in -" + std::to_string((int)kSplashSwingMaxDeg) + " .. " + std::to_string((int)kSplashSwingMaxDeg));
						if (!(lift >= -kSplashLiftMaxDeg && lift <= kSplashLiftMaxDeg))
							problems.push_back(vw + ": liftDegrees must be in -" + std::to_string((int)kSplashLiftMaxDeg) + " .. " + std::to_string((int)kSplashLiftMaxDeg));
						const float sideways = action.Num("screenSideways");
						if (!(sideways >= 0.0f && sideways <= 1.0f)) problems.push_back(vw + ": screenSideways must be in 0 .. 1");
						int weight = 0;
						while (weight < HitWeight::kCount && action.Text("weight") != kWeightNames[weight]) ++weight;
						if (weight < HitWeight::kCount && m_tune != nullptr && m_vfx != nullptr)
						{
							const std::string& effect = m_tune->rows[weight].splash;
							if (!effect.empty() && !m_vfx->Has(effect))
								problems.push_back(vw + ": no effect \"" + effect + "\" (fight.json hitVfx." + kWeightNames[weight] + ".splash names it; Game/Assets/Vfx/<name>.vfx.json)");
						}
					}
					cue.actions.push_back(std::move(action));
				}
				cues.push_back(std::move(cue));
			}
	}

	if (!problems.empty())
	{
		std::wstring msg = L"DIRECTOR REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) + L" problems, no cue plays):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		m_fileStatus = "director.json REFUSED (see the log)";
		return false;
	}
	m_slow = slow;
	m_contact = contact;
	m_cues = std::move(cues);
	m_loaded = true;
	m_fileStatus = "director.json loaded";
	Debug::Log(L"Director: " + std::to_wstring(m_cues.size()) + L" cues from " + Debug::ToWideString(path.c_str()) + L"\n");
	if (!skipped.empty())
	{
		std::string rows, sources;
		for (const std::string& r : skipped) rows += (rows.empty() ? "" : ", ") + r;
		for (const std::string& r : m_refusedSources) sources += (sources.empty() ? "" : ", ") + r;
		Debug::Log(Debug::ToWideString(("Director: " + std::to_string(skipped.size()) + " cues never play this run, their attack's timeline file was refused (" +
			sources + "): " + rows + "\n").c_str()));
	}
	return true;
}

bool ScenarioDirector::Save(const std::string& path) const
{
	json root;
	root["version"] = 1;
	root["slowMotion"] = { { "scale", m_slow.scale }, { "seconds", m_slow.seconds }, { "releaseSeconds", m_slow.releaseSeconds } };
	root["contact"] = { { "along", m_contact.along }, { "height", m_contact.height } };
	json cues = json::array();
	for (const Cue& c : m_cues)
	{
		json when = json::object();
		if (c.hitType != HitType::None) when["hitType"] = kHitTypeNames[(int)c.hitType];
		if (!c.attackTag.empty()) when["attackTag"] = c.attackTag;
		if (!c.victimState.empty()) when["victimState"] = c.victimState;
		if (!c.victimActor.empty()) when["victimActor"] = c.victimActor;
		if (!c.victimEffects.empty()) when["victimEffects"] = c.victimEffects;
		if (!c.damage.empty()) when["damage"] = c.damage;
		if (!c.signal.empty()) when["signal"] = c.signal;
		if (!c.signalName.empty()) when["name"] = c.signalName;
		if (c.hasValue) when["value"] = c.value;
		json actions = json::array();
		for (const DirectorAction& action : c.actions)
		{
			json vj = { { "action", action.name } };
			for (const auto& [k, x] : action.numbers) vj[k] = x;
			for (const auto& [k, t] : action.texts) vj[k] = t;
			actions.push_back(vj);
		}
		json cue = { { "id", c.id }, { "name", c.name }, { "when", when }, { "do", actions } };
		if (c.also) cue["also"] = true;
		cues.push_back(cue);
	}
	root["cues"] = cues;
	JsonUtil::RoundAll(root);
	std::ofstream f(path, std::ios::binary);
	if (!f) return false;
	f << root.dump(2) << "\n";
	return (bool)f;
}

void ScenarioDirector::RequestTimeScale(float scale, const std::vector<const void*>& offCurve) { GameTime::SetTimeScale(scale, offCurve); }

void ScenarioDirector::RequestHitStop(GameObject* who, int frames)
{
	if (who == nullptr) return;
	if (TimelinePlaylist* playlist = who->GetComponent<TimelinePlaylist>()) playlist->Freeze(frames);
}

bool ScenarioDirector::Matches(const Cue& cue, const HitResult& hit, const DamageEvent* damage) const
{
	if (!cue.signal.empty()) return false;
	if (cue.hitType != HitType::None && cue.hitType != hit.type) return false;
	if (!cue.attackTag.empty())
	{
		const IAttacker* attacker = dynamic_cast<const IAttacker*>(hit.attacker);
		if (!TagMatches(cue.attackTag, attacker != nullptr ? attacker->GetAttackTag() : std::string())) return false;
	}
	IHitReceiver* victim = dynamic_cast<IHitReceiver*>(hit.victim);
	if (!cue.victimState.empty() && (victim == nullptr || cue.victimState != victim->GetStateName())) return false;
	if (!cue.victimActor.empty() && (victim == nullptr || cue.victimActor != victim->GetActorId())) return false;
	for (const std::string& tag : cue.victimEffects)
		if (victim == nullptr || victim->GetEffects() == nullptr || !victim->GetEffects()->HasTag(tag)) return false;
	if (!cue.damage.empty())
	{
		if (damage == nullptr) return false;
		if (cue.damage == "died" && !damage->died) return false;
		if (cue.damage == "phaseEnded" && !damage->phaseEnded) return false;
		if (cue.damage == "staggerBroke" && !damage->staggerBroke) return false;
		if (cue.damage == "flinched" && !damage->flinched) return false;
		if (cue.damage == "hpLost" && !(damage->hpAfter < damage->hpBefore)) return false;
	}
	return true;
}

void ScenarioDirector::Resolve(const std::vector<HitResult>& hits, const std::vector<DamageEvent>& damageEvents)
{
	if (!m_loaded) return;
	PlayHitCues(hits, damageEvents);
	PlaySignalCues();
}

void ScenarioDirector::PlayHitCues(const std::vector<HitResult>& hits, const std::vector<DamageEvent>& damageEvents)
{
	for (const HitResult& hit : hits)
	{
		if (hit.type == HitType::None) continue;
		const DamageEvent* v = nullptr;
		for (const DamageEvent& s : damageEvents) if (s.attacker == hit.attacker && s.victim == hit.victim && s.type == hit.type) v = &s;
		bool decided = false;
		for (const Cue& cue : m_cues)
		{
			if ((decided && !cue.also) || !Matches(cue, hit, v)) continue;
			Context ctx{ hit.attacker, hit.victim, nullptr, 0 };
			ctx.hitDirection = hit.direction;
			Play(cue, ctx);
			decided |= !cue.also;
		}
	}
}

void ScenarioDirector::PlaySignalCues()
{
	m_inbox.BeginTick();
	for (const Signal* e : m_inbox.Visible())
	{
		bool decided = false;
		for (const Cue& cue : m_cues)
		{
			if ((decided && !cue.also) || cue.signal != e->id || (cue.hasValue && e->payload.value != cue.value) ||
				!TagMatches(cue.signalName, e->payload.name)) continue;
			Context ctx{ e->payload.source, e->payload.other, e, 0 };
			Play(cue, ctx);
			decided |= !cue.also;
		}
	}
	m_inbox.EndTick(ClockSteps{ 1.0f, GameTime::CurveScale(), GameTime::CurveScale() });
}

void ScenarioDirector::Play(const Cue& cue, Context& ctx)
{
	for (const DirectorAction& action : cue.actions) PlayAction(action, ctx);
}

DirectX::XMFLOAT3 ScenarioDirector::ContactPoint(GameObject* attacker, GameObject* victim) const
{
	const DirectX::XMFLOAT3 a = attacker->transform->GetPosition(), v = victim->transform->GetPosition();
	const float k = m_contact.along;
	return { a.x + (v.x - a.x) * k, a.y + (v.y - a.y) * k + m_contact.height, a.z + (v.z - a.z) * k };
}

bool ScenarioDirector::HasWeightEffect(const std::string& effect) const
{
	if (effect.empty()) return false;
	if (m_vfx->Has(effect)) return true;
	static std::unordered_set<std::string> reported;
	if (reported.insert(effect).second) Debug::Log(L"VFX: no effect \"" + Debug::ToWideString(effect.c_str()) + L"\" (fight.json hitVfx names it): nothing played\n");
	return false;
}

DirectX::XMFLOAT3 ScenarioDirector::SplashDirection(DirectX::XMFLOAT3 flat, const GameObject* attacker, float swingDegrees, float liftDegrees) const
{
	const IAttacker* striker = dynamic_cast<const IAttacker*>(attacker);
	const float side = striker != nullptr ? striker->GetStrikeSide() : 0.0f;
	using namespace DirectX;
	const XMVECTOR up = XMVectorSet(0, 1, 0, 0), dir = XMLoadFloat3(&flat);
	const XMVECTOR right = XMVector3Cross(dir, up);
	const float yaw = XMConvertToRadians(side * swingDegrees), pitch = XMConvertToRadians(liftDegrees);
	const XMVECTOR flatTurned = XMVectorAdd(XMVectorScale(dir, cosf(yaw)), XMVectorScale(right, sinf(yaw)));
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3Normalize(XMVectorAdd(XMVectorScale(flatTurned, cosf(pitch)), XMVectorScale(up, sinf(pitch)))));
	return out;
}

DirectX::XMFLOAT3 ScenarioDirector::TowardScreenPlane(DirectX::XMFLOAT3 dir, float amount) const
{
	using namespace DirectX;
	const CameraComponent* cam = m_camera != nullptr ? m_camera->GetComponent<CameraComponent>() : nullptr;
	if (cam == nullptr || amount <= 0.0f) return dir;
	const XMVECTOR screenRight = cam->Right(), forward = cam->Forward();
	const XMVECTOR d = XMLoadFloat3(&dir);
	XMVECTOR across = XMVectorSubtract(d, XMVectorScale(forward, XMVectorGetX(XMVector3Dot(d, forward))));
	if (XMVectorGetX(XMVector3LengthSq(across)) < kScreenPlaneMinSq)
		across = XMVectorGetX(XMVector3Dot(d, screenRight)) < 0.0f ? XMVectorNegate(screenRight) : screenRight;
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3Normalize(XMVectorAdd(XMVectorScale(d, 1.0f - amount), XMVectorScale(XMVector3Normalize(across), amount))));
	return out;
}

void ScenarioDirector::PlayAction(const DirectorAction& action, Context& ctx)
{
	const std::string& name = action.name;
	const bool hasPair = ctx.attacker != nullptr && ctx.victim != nullptr;
	if (name == "time.HitStop")
	{
		ctx.hitStopFrames = (int)action.Num("frames");
		RequestHitStop(ctx.attacker, ctx.hitStopFrames);
		GameObject* other = ctx.victim;
		if (other == nullptr)
			if (const IAttacker* source = dynamic_cast<const IAttacker*>(ctx.attacker)) other = source->GetCurrentTarget();
		RequestHitStop(other, ctx.hitStopFrames);
	}
	else if (name == "sequence.Counter") { if (hasPair) StartCounter(ctx, action); }
	else if (name == "sequence.PerfectDodge") StartPerfectDodge(ctx);
	else if (name == "motion.Pushback")
	{
		if (!hasPair) return;
		HitMotion* motion = ctx.victim->GetComponent<HitMotion>();
		if (motion == nullptr) return;
		const float delay = ctx.hitStopFrames * (float)TimestepConfig::kSecondsPerUpdate;
		const DirectX::XMFLOAT3 push = PushDirection(ctx.hitDirection, ctx.attacker, ctx.victim);
		const DirectX::XMFLOAT3 line = FlatDirection(ctx.attacker->transform->GetPosition(), ctx.victim->transform->GetPosition());
		const float sideways = fabsf(push.x * line.z - push.z * line.x);
		const float distance = action.Num("distance") + (action.Num("sideDistance") - action.Num("distance")) * sideways;
		motion->PlayPushback(push, distance, action.Num("seconds"), delay);
	}
	else if (name == "camera.Shake") { if (m_camera) m_camera->Shake(action.Num("seconds"), action.Num("amplitude"), action.Num("sustain"), action.Num("rampIn")); }
	else if (name == "camera.Kick") { if (m_camera) m_camera->Kick(action.Text("kick")); }
	else if (name == "camera.Frame") { if (m_camera) m_camera->Frame(action.Text("profile"), ctx.attacker); }
	else if (name == "camera.Release") { if (m_camera) m_camera->ReleaseFraming(action.Text("profile")); }
	else if (name == "cutscene.Play") { if (m_cutscenes) m_cutscenes->Play(action.Text("cutscene")); }
	else if (name == "camera.KickSideways")
	{
		const IAttacker* attacker = dynamic_cast<const IAttacker*>(ctx.attacker);
		if (m_camera && attacker) m_camera->KickSideways(attacker->GetStrikeSide() * action.Num("sideSign"), action.Num("amount"));
	}
	else if (name == "sparks.Burst")
	{
		if (!hasPair) return;
		HitSparks::BurstArgs args{ (int)action.Num("count"), action.Num("speed"), action.Num("speedMinShare"), action.Num("spread"), action.Num("length") };
		m_sparks.Burst(ContactPoint(ctx.attacker, ctx.victim), ctx.attacker->transform->GetPosition(), ctx.victim->transform->GetPosition(), args);
	}
	else if (name == "sparks.KneePressure")
	{
		const IAttacker* attacker = dynamic_cast<const IAttacker*>(ctx.attacker);
		const IHitReceiver* victim = dynamic_cast<const IHitReceiver*>(ctx.victim);
		DirectX::XMFLOAT3 knee{};
		if (attacker == nullptr || victim == nullptr || !attacker->StrikePoint(knee)) return;
		m_sparks.KneePressure(knee, victim->GetBodyCenter(), { action.Num("scale"), (int)action.Num("jetCount"), (int)action.Num("ringCount"), action.Num("bodyRingBack") });
	}
	else if (name == "vfx.PlayHit" || name == "vfx.PlaySplash")
	{
		if (m_vfx == nullptr || m_tune == nullptr || !hasPair) return;
		int weight = 0;
		while (weight < HitWeight::kCount && action.Text("weight") != kWeightNames[weight]) ++weight;
		const HitVfxTuning::Row& row = m_tune->rows[std::clamp(weight, 0, HitWeight::kCount - 1)];
		const bool splash = name == "vfx.PlaySplash";
		const std::string& effect = splash ? row.splash : row.effect;
		if (!HasWeightEffect(effect)) return;
		VfxContext vc;
		vc.scale = splash ? row.splashScale : row.scale;
		vc.position = ContactPoint(ctx.attacker, ctx.victim);
		vc.direction = FlatDirection(ctx.attacker->transform->GetPosition(), ctx.victim->transform->GetPosition());
		if (splash)
		{
			vc.direction = SplashDirection(vc.direction, ctx.attacker, action.Num("swingDegrees"), action.Num("liftDegrees"));
			vc.direction = TowardScreenPlane(vc.direction, action.Num("screenSideways"));
		}
		m_vfx->Play(effect, vc);
	}
	else if (name == "sparks.SlamRing")
	{
		if (ctx.signal == nullptr || ctx.attacker == nullptr) return;
		if (const GroundSlam* slam = ctx.attacker->GetComponent<GroundSlam>()) m_sparks.SlamRing(*slam, ctx.signal->payload.position, ctx.signal->payload.value);
	}
	else if (name == "vfx.PlayAtEvent")
	{
		if (m_vfx == nullptr || ctx.signal == nullptr) return;
		VfxContext vc;
		vc.position = ctx.signal->payload.position;
		vc.position.y += action.Num("offsetY");
		vc.direction = { 0.0f, 0.0f, 1.0f };
		m_vfx->Play(action.Text("effect"), vc);
	}
	else if (name == "sound.Play") Sound::PlaySe(Debug::ToWideString(action.Text("file").c_str()));
	else if (name == "target.FreezeForFury" || name == "target.EndFuryFreeze")
	{
		const IAttacker* source = dynamic_cast<const IAttacker*>(ctx.attacker);
		IHitReceiver* target = source != nullptr ? dynamic_cast<IHitReceiver*>(source->GetCurrentTarget()) : nullptr;
		if (target == nullptr) return;
		if (name == "target.FreezeForFury") target->FreezeForFury();
		else target->EndFuryFreeze();
	}
	else if (name == "time.WorldSlow")
	{
		m_worldSlow = WorldSlow{ true, action.Num("scale"), ctx.attacker };
		RequestTimeScale(m_worldSlow.scale, { m_worldSlow.keep });
	}
	else if (name == "time.WorldNormal")
	{
		m_worldSlow = WorldSlow{};
		RequestTimeScale(1.0f);
	}
	else if (name == "screenFx.Play")
	{
		if (m_screen == nullptr) return;
		if (action.Text("length") == "slowMotion") { if (ctx.hasSlowWindow) m_screen->Play(action.Text("profile"), ctx.slowWindow); }
		else m_screen->Play(action.Text("profile"), SlowWindow{});
	}
	else if (name == "screenFx.Stop") { if (m_screen != nullptr) m_screen->Stop(action.Text("profile")); }
	else if (name == "screenFx.PlayHurtFlash") { if (m_screen != nullptr) m_screen->PlayHurtFlash(); }
	else if (name == "aura.Follow")
	{
		if (m_aura != nullptr && ctx.signal != nullptr) m_aura->Show(action.Text("profile"), ctx.attacker, (int)lroundf(ctx.signal->payload.value));
	}
	else if (name == "vfx.PlayAtSource")
	{
		if (m_vfx == nullptr || ctx.attacker == nullptr) return;
		m_vfx->Play(action.Text("effect"), VfxLibrary::AtFeet(*ctx.attacker, action.Num("offsetY"), 1.0f));
	}
}

void ScenarioDirector::StartCounter(Context& ctx, const DirectorAction& action)
{
	m_counter = CounterRun{};
	m_counter.active = true;
	m_counter.attacker = ctx.attacker;
	m_counter.victim = ctx.victim;
	m_counter.impactSeconds = ctx.hitStopFrames * (float)TimestepConfig::kSecondsPerUpdate;
	m_counter.knockbackDir = PushDirection(ctx.hitDirection, ctx.attacker, ctx.victim);
	m_counter.knockbackDistance = action.Num("knockbackDistance");
	m_counter.knockbackSeconds = action.Num("knockbackSeconds");
	m_counter.window = SlowWindow{ m_counter.impactSeconds, m_slow.seconds, m_slow.releaseSeconds };
	ctx.hasSlowWindow = true;
	ctx.slowWindow = m_counter.window;
	if (m_camera != nullptr)
	{
		m_camera->PlayCounterImpact();
		m_camera->PlayCounterEvent(ctx.attacker, ctx.victim, m_counter.impactSeconds + m_slow.seconds);
	}
}

void ScenarioDirector::StartPerfectDodge(Context& ctx)
{
	m_dodge = DodgeRun{ true, 0.0f, SlowWindow{ 0.0f, m_slow.seconds, 0.0f } };
	ctx.hasSlowWindow = true;
	ctx.slowWindow = m_dodge.window;
	if (m_camera != nullptr) m_camera->PlayDodgeZoom(m_slow.seconds);
}

void ScenarioDirector::Update(float realDeltaTime)
{
	UpdateCounter(realDeltaTime);
	UpdateDodge(realDeltaTime);
	UpdateWorldSlow();
}

void ScenarioDirector::UpdateCounter(float realDeltaTime)
{
	if (!m_counter.active) return;
	m_counter.time += realDeltaTime;
	const float t = m_counter.time;
	const float slowEnd = m_counter.window.GetHoldEnd();
	RequestTimeScale(ScaleFor(m_counter.window, t));

	if (t >= slowEnd && m_counter.victim != nullptr && !m_counter.knockbackTold)
	{
		m_counter.knockbackTold = true;
		if (IHitReceiver* victim = dynamic_cast<IHitReceiver*>(m_counter.victim)) victim->EndCounterFreeze();
		if (HitMotion* motion = m_counter.victim->GetComponent<HitMotion>())
			motion->PlayKnockback(m_counter.knockbackDir, m_counter.knockbackDistance, m_counter.knockbackSeconds, t, slowEnd);
	}
	if (t >= m_counter.window.GetEnd() && t >= slowEnd + m_counter.knockbackSeconds)
	{
		m_counter.active = false;
		RequestTimeScale(1.0f);
	}
}

void ScenarioDirector::UpdateDodge(float realDeltaTime)
{
	if (!m_dodge.active) return;
	m_dodge.time += realDeltaTime;
	RequestTimeScale(ScaleFor(m_dodge.window, m_dodge.time));
	if (m_dodge.time >= m_dodge.window.GetEnd()) m_dodge.active = false;
}

void ScenarioDirector::UpdateWorldSlow()
{
	if (m_worldSlow.active) RequestTimeScale(m_worldSlow.scale, { m_worldSlow.keep });
}

float ScenarioDirector::ScaleFor(const SlowWindow& window, float t) const
{
	float release = 0.0f;
	switch (window.At(t, release))
	{
	case SlowWindow::Phase::Hold: return m_slow.scale;
	case SlowWindow::Phase::Release: return m_slow.scale + (1.0f - m_slow.scale) * release;
	default: return 1.0f;
	}
}

std::vector<std::string> ScenarioDirector::GetMissingScreenProfiles() const
{
	std::vector<std::string> missing;
	for (const Cue& cue : m_cues)
		for (const DirectorAction& action : cue.actions)
			if ((action.name == "screenFx.Play" || action.name == "screenFx.Stop") && (m_screen == nullptr || !m_screen->HasProfile(action.Text("profile"))))
				missing.push_back("cue " + cue.id + ": " + action.name + " names screen profile \"" + action.Text("profile") + "\", not in fight.json screenProfiles");
	return missing;
}

void ScenarioDirector::Reset()
{
	m_counter = CounterRun{};
	m_dodge = DodgeRun{};
	m_worldSlow = WorldSlow{};
	m_inbox.Clear();
	RequestTimeScale(1.0f);
}

void ScenarioDirector::DrawTuningUI()
{
	ImGui::TextDisabled("Cue table: %s", m_path.c_str());
	if (ImGui::Button("Save director.json")) m_fileStatus = Save(m_path) ? "director.json saved" : "director.json save FAILED";
	ImGui::SameLine();
	if (ImGui::Button("Reload director.json")) Load(m_path);
	if (!m_fileStatus.empty()) ImGui::TextDisabled("%s", m_fileStatus.c_str());
	ImGui::SeparatorText("Slow motion (counter, perfect dodge)");
	ImGui::SliderFloat("Slow-mo speed", &m_slow.scale, 0.05f, 1.0f);
	ImGui::SliderFloat("Slow-mo seconds (real)", &m_slow.seconds, 0.0f, 2.0f);
	ImGui::SliderFloat("Release seconds (real)", &m_slow.releaseSeconds, 0.01f, 1.0f);
	ImGui::SeparatorText("Contact point (sparks, hit VFX)");
	ImGui::SliderFloat("Along (0 attacker, 1 victim)", &m_contact.along, 0.0f, 1.0f);
	ImGui::SliderFloat("Height (m)", &m_contact.height, 0.0f, 3.0f);
	ImGui::SeparatorText("Cues");
	for (Cue& cue : m_cues)
	{
		if (!ImGui::TreeNode(cue.id.c_str(), "%s", cue.name.c_str())) continue;
		for (size_t i = 0; i < cue.actions.size(); ++i)
		{
			DirectorAction& action = cue.actions[i];
			ImGui::PushID((int)i);
			ImGui::TextUnformatted(action.name.c_str());
			for (auto& [k, x] : action.numbers) ImGui::DragFloat(k.c_str(), &x, 0.01f);
			for (auto& [k, t] : action.texts) ImGui::TextDisabled("%s: %s", k.c_str(), t.c_str());
			ImGui::PopID();
		}
		ImGui::TreePop();
	}
}
