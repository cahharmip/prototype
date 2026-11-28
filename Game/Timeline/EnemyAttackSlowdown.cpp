#include "EnemyAttackSlowdown.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Core/JsonUtil.h"
#include <algorithm>
#include <cstdio>
#include <fstream>

using nlohmann::json;

namespace
{
	// the file's ranges: a slow window is at least one frame and at most a second of the attack
	constexpr int kSlowFramesMin = 1, kSlowFramesMax = 60;
	// < 1 or it is not a slowdown; > 0 or the attack would stop forever
	constexpr float kPlaySpeedMin = 0.05f, kPlaySpeedMax = 0.95f;

	struct Setting
	{
		int slowFrames = 0;   // attack timeline frames slowed before the collider opens
		float playSpeed = 1.0f; // timeline frames per tick inside the window
	};

	struct Placed
	{
		std::string attack, hit;
		int start = 0, end = 0;
		float playSpeed = 1.0f;
		std::string note; // how the window was placed, for the log
	};

	std::string Fmt(float x) { char b[32]; snprintf(b, sizeof(b), "%g", x); return b; }
	std::string Range(int s, int e) { return std::to_string(s) + "-" + std::to_string(e); }
	bool Overlap(int s0, int e0, int s1, int e1) { return s0 < e1 && s1 < e0; }

	// Q-13: keys known, present, the right type, in range; a problem is listed, never defaulted
	void Keys(const json& o, const std::string& where, std::initializer_list<const char*> known, std::vector<std::string>& problems)
	{
		for (auto it = o.begin(); it != o.end(); ++it)
		{
			bool ok = false;
			for (const char* k : known) ok |= it.key() == k;
			if (!ok) problems.push_back(where + ": unknown key \"" + it.key() + "\"");
		}
	}
	void ReadSetting(const json& o, const std::string& where, bool required, Setting& out, std::vector<std::string>& problems)
	{
		auto frames = o.find("slowFrames");
		if (frames == o.end()) { if (required) problems.push_back(where + ": \"slowFrames\" is missing"); }
		else if (!frames->is_number_integer() || frames->get<int>() < kSlowFramesMin || frames->get<int>() > kSlowFramesMax)
			problems.push_back(where + ".slowFrames = " + frames->dump() + " must be a whole number in " +
				std::to_string(kSlowFramesMin) + " .. " + std::to_string(kSlowFramesMax));
		else out.slowFrames = frames->get<int>();

		auto speed = o.find("playSpeed");
		if (speed == o.end()) { if (required) problems.push_back(where + ": \"playSpeed\" is missing"); }
		else if (!speed->is_number() || !(speed->get<float>() >= kPlaySpeedMin && speed->get<float>() <= kPlaySpeedMax))
			problems.push_back(where + ".playSpeed = " + speed->dump() + " must be a number in " + Fmt(kPlaySpeedMin) + " .. " + Fmt(kPlaySpeedMax));
		else out.playSpeed = speed->get<float>();
	}

	// The window sits right before the collider opens: [open - slowFrames, open). When the hit's own authored
	// speed-up already covers those frames (Pattern1's thrust is x2 from 80, its collider opens at 85), the
	// speed-up IS the strike's launch: the slow window then ends where the speed-up starts and keeps its length
	// (slow wind-up, then the fast snap) instead of fighting it for the same frames.
	Placed Place(const EnemyAttackSlowdown::Attack& attack, const EnemyAttackSlowdown::Hit& hit, const Setting& s)
	{
		Placed p{ attack.timeline, hit.id, hit.colliderStart - s.slowFrames, hit.colliderStart, s.playSpeed, "" };
		for (const EnemyAttackSlowdown::SpeedWindow& w : attack.authored)
		{
			if (w.start < hit.colliderStart && Overlap(p.start, p.end, w.start, w.end))
			{
				p.note = " (moved from " + Range(p.start, p.end) + ": ends where " + w.name + " x" + Fmt(w.speed) +
					" starts, " + Range(w.start, w.end) + ")";
				p.end = w.start;
				p.start = w.start - s.slowFrames;
				break;
			}
		}
		return p;
	}
}

bool EnemyAttackSlowdown::Apply(const std::string& path, const std::vector<Attack>& attacks)
{
	std::vector<std::string> problems;
	json j;
	{
		std::ifstream in(path);
		if (!in) problems.push_back("cannot open the file");
		else
		{
			j = json::parse(in, nullptr, false);
			if (j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
		}
	}

	std::vector<Placed> placed;
	std::vector<std::string> skipped; // swipe hits, for the log
	if (problems.empty())
	{
		Keys(j, "file", { "version", "defaults", "attacks" }, problems);
		auto version = j.find("version");
		if (version == j.end() || !version->is_number_integer() || version->get<int>() != 1)
			problems.push_back("file: \"version\" must be 1");

		Setting defaults;
		auto d = j.find("defaults");
		if (d == j.end() || !d->is_object()) problems.push_back("file: \"defaults\" must be an object");
		else
		{
			Keys(*d, "defaults", { "slowFrames", "playSpeed" }, problems);
			ReadSetting(*d, "defaults", true, defaults, problems);
		}

		auto list = j.find("attacks");
		if (list == j.end() || !list->is_object()) problems.push_back("file: \"attacks\" must be an object of attacks by timeline name");
		else
		{
			for (auto it = list->begin(); it != list->end(); ++it)
			{
				bool known = false;
				for (const Attack& a : attacks) known |= a.timeline == it.key();
				if (!known) problems.push_back("attacks: unknown attack \"" + it.key() + "\"");
			}
			for (const Attack& a : attacks)
			{
				const std::string where = "attacks." + a.timeline;
				auto entry = list->find(a.timeline);
				if (entry == list->end()) { problems.push_back(where + " is missing (every enemy attack is listed, swipes too)"); continue; }
				if (!entry->is_object()) { problems.push_back(where + " must be an object of hits by id"); continue; }
				for (auto it = entry->begin(); it != entry->end(); ++it)
				{
					bool known = false;
					for (const Hit& h : a.hits) known |= h.id == it.key();
					if (!known) problems.push_back(where + ": unknown hit \"" + it.key() + "\"");
				}
				for (const Hit& h : a.hits)
				{
					const std::string at = where + "." + h.id;
					auto hit = entry->find(h.id);
					if (hit == entry->end()) { problems.push_back(at + " is missing"); continue; }
					if (!hit->is_object()) { problems.push_back(at + " must be an object"); continue; }
					Keys(*hit, at, { "swipe", "slowFrames", "playSpeed" }, problems);
					auto swipe = hit->find("swipe");
					if (swipe == hit->end() || !swipe->is_boolean()) { problems.push_back(at + ": \"swipe\" must be true / false"); continue; }
					if (swipe->get<bool>())
					{
						// D-84: no slow window on a swipe; a number here would be a value nobody sees work
						if (hit->contains("slowFrames") || hit->contains("playSpeed"))
							problems.push_back(at + ": a swipe gets no slow window (D-84), remove slowFrames / playSpeed");
						skipped.push_back(a.timeline + "/" + h.id);
						continue;
					}
					Setting s = defaults;
					ReadSetting(*hit, at, false, s, problems);
					placed.push_back(Place(a, h, s));
				}
			}
		}

		// Windows on the same target (the timeline's playSpeed) must not overlap: StateTimelineTrack writes the
		// value of the track that runs last, so an overlap would silently drop one of them. A slow window also
		// stays out of every collider window: it slows the wind-up, never a hit while it can land.
		for (size_t i = 0; i < placed.size(); ++i)
		{
			const Placed& p = placed[i];
			const std::string at = "attacks." + p.attack + "." + p.hit + " (slow " + Range(p.start, p.end) + ")";
			const Attack* a = nullptr;
			for (const Attack& x : attacks) if (x.timeline == p.attack) a = &x;
			if (p.start < 0) problems.push_back(at + ": starts before frame 0");
			for (const SpeedWindow& w : a->authored)
				if (Overlap(p.start, p.end, w.start, w.end))
					problems.push_back(at + ": overlaps the timeline's " + w.name + " x" + Fmt(w.speed) + " " + Range(w.start, w.end));
			for (const Hit& h : a->hits)
				if (Overlap(p.start, p.end, h.colliderStart, h.colliderEnd))
					problems.push_back(at + ": overlaps the collider of hit " + h.id + " " + Range(h.colliderStart, h.colliderEnd));
			for (size_t k = i + 1; k < placed.size(); ++k)
				if (placed[k].attack == p.attack && Overlap(p.start, p.end, placed[k].start, placed[k].end))
					problems.push_back(at + ": overlaps the slow window of hit " + placed[k].hit + " " + Range(placed[k].start, placed[k].end));
		}
	}

	if (!problems.empty())
	{
		std::wstring msg = L"ENEMY ATTACK SLOWDOWN REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, no slow window is added: the attacks keep their authored speed):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}

	std::wstring log = L"Enemy attack slowdown (" + Debug::ToWideString(path.c_str()) + L"), timeline frames [start-end):\n";
	for (const Placed& p : placed)
		log += L"  " + Debug::ToWideString((p.attack + "/" + p.hit + " slow " + Range(p.start, p.end) + " x" + Fmt(p.playSpeed) + p.note).c_str()) + L"\n";
	for (const std::string& s : skipped) log += L"  " + Debug::ToWideString(s.c_str()) + L" swipe: no slow window (D-84)\n";
	Debug::Log(log);

	// Added at the FRONT of each timeline, earliest window first: a window that ends where an authored speed-up
	// starts must update before it (Timeline::AddTrackFirst), or its exit write of 1 lands on the speed-up's frame.
	std::sort(placed.begin(), placed.end(), [](const Placed& x, const Placed& y) { return x.start > y.start; });
	for (const Placed& p : placed)
	{
		Timeline* tl = nullptr;
		for (const Attack& a : attacks) if (a.timeline == p.attack) tl = a.target;
		tl->AddTrackFirst(new StateTimelineTrack<float>(p.start, p.end, p.playSpeed, 1.0f,
			[tl](const float& speed) { tl->playSpeed = speed; }));
	}
	return true;
}
