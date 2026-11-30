#include "EnemyAttackSlowdown.h"
#include "../../Engine/Component/PlaySpeedTrack.h"
#include "../../Engine/Core/JsonStrict.h"
#include <fstream>
#include <sstream>

using nlohmann::json;
using JsonStrict::Fmt;
using JsonStrict::Strict;

namespace
{
	// the file's ranges: a slow window is at least one frame and at most a second of the attack
	constexpr int kSlowFramesMin = 1, kSlowFramesMax = 60;
	// < 1 or it is not a slowdown; > 0 or the attack would stop forever
	constexpr float kPlaySpeedMin = 0.05f, kPlaySpeedMax = 0.95f;

	struct Setting
	{
		int slowTimelineFrames = 0; // attack timeline frames slowed before the collider opens
		float playSpeed = 1.0f;     // timeline frames per world tick inside the window
	};

	using EnemyAttackSlowdown::Placed;
	using EnemyAttackSlowdown::Window;

	std::string Range(int s, int e) { return std::to_string(s) + "-" + std::to_string(e); }
	bool Overlap(const Window& a, int s, int e) { return a.start < e && s < a.end; }

	// The window sits right before the collider opens: [open - frames, open). When one of the timeline's own
	// speed-ups already covers those frames and starts before the collider opens (pattern 1's thrust snaps a few
	// frames before its collider opens), that speed-up IS the strike's launch: the slow window then ends where the
	// speed-up starts and keeps its length (slow wind-up, then the fast snap) instead of fighting it for the same frames.
	Placed PlaceOne(const EnemyAttackSlowdown::Attack& attack, const std::vector<Window>& own,
		const EnemyAttackSlowdown::Hit& hit, const Setting& s)
	{
		Placed p{ &attack, hit.id, { hit.colliderStart - s.slowTimelineFrames, hit.colliderStart, s.playSpeed }, "" };
		for (const Window& w : own)
		{
			if (w.start < hit.colliderStart && Overlap(w, p.window.start, p.window.end))
			{
				p.note = " (moved from " + Range(p.window.start, p.window.end) + ": ends where the timeline's x" + Fmt(w.speed) +
					" window " + Range(w.start, w.end) + " starts)";
				p.window.end = w.start;
				p.window.start = w.start - s.slowTimelineFrames;
				break;
			}
		}
		return p;
	}
}

EnemyAttackSlowdown::Plan EnemyAttackSlowdown::Place(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks,
	const std::vector<std::vector<Window>>& own)
{
	std::ifstream in(path);
	std::ostringstream text;
	if (in) text << in.rdbuf();
	return PlaceText((bool)in, text.str(), actorId, attacks, own);
}

EnemyAttackSlowdown::Plan EnemyAttackSlowdown::PlaceText(bool readable, const std::string& text, const std::string& actorId,
	const std::vector<Attack>& attacks, const std::vector<std::vector<Window>>& own)
{
	Plan plan;
	std::vector<std::string>& problems = plan.problems;
	json j;
	if (!readable) problems.push_back("cannot open the file");
	else
	{
		j = json::parse(text, nullptr, false);
		if (j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
	}

	std::vector<Placed>& placed = plan.windows;
	std::vector<std::string>& skipped = plan.swipes;
	if (problems.empty())
	{
		// whose timelines the file is about comes first: for another actor nothing else in it applies
		std::string actor;
		Strict s{ problems };
		if (const json* a = s.Find(j, "actor", "file"))
		{
			if (!a->is_string() || a->get<std::string>().empty()) problems.push_back("file.actor must be the id of the actor whose timelines it covers");
			else actor = a->get<std::string>();
		}
		plan.covers = actor == actorId;
		if (problems.empty() && !plan.covers) return plan;
		s.Keys(j, "file", { "version", "actor", "defaults", "attacks" });
		int version = 0;
		s.Int(j, "version", version, 1, 1, "file");

		Setting defaults;
		if (const json* d = s.Find(j, "defaults", "file"))
		{
			if (!d->is_object()) problems.push_back("defaults must be an object");
			else
			{
				s.Keys(*d, "defaults", { "slowTimelineFrames", "playSpeed" }, { { "slowFrames", "slowTimelineFrames (attack timeline frames)" } });
				s.Int(*d, "slowTimelineFrames", defaults.slowTimelineFrames, kSlowFramesMin, kSlowFramesMax, "defaults");
				s.Num(*d, "playSpeed", defaults.playSpeed, kPlaySpeedMin, kPlaySpeedMax, "defaults");
			}
		}

		const json* list = s.Find(j, "attacks", "file");
		if (list != nullptr && !list->is_object()) problems.push_back("attacks must be an object of attacks by timeline name");
		else if (list != nullptr)
		{
			for (auto it = list->begin(); it != list->end(); ++it)
			{
				bool known = false;
				for (const Attack& a : attacks) known |= a.timeline == it.key();
				if (!known) problems.push_back("attacks: unknown attack \"" + it.key() + "\"");
			}
			for (size_t ai = 0; ai < attacks.size(); ++ai)
			{
				const Attack& a = attacks[ai];
				if (a.refused) continue; // its hits are unknown; its own refusal already names the file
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
					s.Keys(*hit, at, { "swipe", "slowTimelineFrames", "playSpeed" }, { { "slowFrames", "slowTimelineFrames (attack timeline frames)" } });
					bool swipe = h.swipe;
					const size_t before = problems.size();
					JsonStrict::Bool(s, *hit, "swipe", swipe, at);
					if (problems.size() != before) continue;
					// the flag states which hits are exempt (the swipe is a slow move already); it must match the clip the hit plays
					if (swipe != h.swipe)
					{
						problems.push_back(at + ".swipe = " + (swipe ? "true" : "false") + ", but this hit " +
							(h.swipe ? "is" : "is not") + " the swipe clip");
						continue;
					}
					if (swipe)
					{
						// no slow window on a swipe (it is slow already); a number here would be a value nobody sees work
						if (hit->contains("slowTimelineFrames") || hit->contains("playSpeed"))
							problems.push_back(at + ": a swipe gets no slow window (it is a slow move already), remove slowTimelineFrames / playSpeed");
						skipped.push_back(a.timeline + "/" + h.id);
						continue;
					}
					Setting setting = defaults;
					if (hit->contains("slowTimelineFrames"))
						s.Int(*hit, "slowTimelineFrames", setting.slowTimelineFrames, kSlowFramesMin, kSlowFramesMax, at);
					if (hit->contains("playSpeed"))
						s.Num(*hit, "playSpeed", setting.playSpeed, kPlaySpeedMin, kPlaySpeedMax, at);
					placed.push_back(PlaceOne(a, own[ai], h, setting));
				}
			}
		}

		// Windows on the same target (the timeline's playSpeed) must not overlap: StateTimelineTrack writes the
		// value of the track that runs last, so an overlap would silently drop one of them. A slow window also
		// stays out of every collider window: it slows the wind-up, never a hit while it can land.
		for (size_t i = 0; i < placed.size(); ++i)
		{
			const Placed& p = placed[i];
			const Window& w = p.window;
			const Attack& a = *p.attack;
			const std::vector<Window>& ownWindows = own[p.attack - attacks.data()];
			const std::string at = "attacks." + a.timeline + "." + p.hit + " (slow " + Range(w.start, w.end) + ")";
			if (w.start < 0) problems.push_back(at + ": starts before frame 0");
			for (const Window& o : ownWindows)
				if (Overlap(o, w.start, w.end))
					problems.push_back(at + ": overlaps the timeline's x" + Fmt(o.speed) + " window " + Range(o.start, o.end));
			for (const Hit& h : a.hits)
				if (Overlap(w, h.colliderStart, h.colliderEnd))
					problems.push_back(at + ": overlaps the collider of hit " + h.id + " " + Range(h.colliderStart, h.colliderEnd));
			for (size_t k = i + 1; k < placed.size(); ++k)
				if (placed[k].attack == p.attack && Overlap(w, placed[k].window.start, placed[k].window.end))
					problems.push_back(at + ": overlaps the slow window of hit " + placed[k].hit + " " +
						Range(placed[k].window.start, placed[k].window.end));
		}
	}
	if (!problems.empty()) placed.clear();
	return plan;
}

bool EnemyAttackSlowdown::Apply(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks)
{
	// each timeline's own play-speed windows, read before any is added here (a window added later in the file is
	// checked the same way)
	std::vector<std::vector<Window>> own;
	for (const Attack& a : attacks)
	{
		std::vector<Window> list;
		if (a.target != nullptr)
			for (const PlaySpeedTrack* t : a.target->PlaySpeedWindows()) list.push_back({ t->startFrame, t->endFrame, t->Speed() });
		own.push_back(list);
	}
	const Plan plan = Place(path, actorId, attacks, own);
	const std::vector<std::string>& problems = plan.problems;
	if (!problems.empty())
	{
		std::wstring msg = L"ENEMY ATTACK SLOWDOWN REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, no slow window is added: the attacks keep their authored speed):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	if (!plan.covers)
	{
		Debug::Log(L"Enemy attack slowdown: " + Debug::ToWideString(path.c_str()) + L" covers another actor's timelines, none of " +
			Debug::ToWideString(actorId.c_str()) + L"'s gets a slow window\n");
		return false;
	}

	std::wstring log = L"Enemy attack slowdown (" + Debug::ToWideString(path.c_str()) + L"), timeline frames [start-end):\n";
	for (const Placed& p : plan.windows)
	{
		log += L"  " + Debug::ToWideString((p.attack->timeline + "/" + p.hit + " slow " + Range(p.window.start, p.window.end) +
			" x" + Fmt(p.window.speed) + p.note).c_str()) + L"\n";
		p.attack->target->AddTrack(new PlaySpeedTrack(p.attack->target, p.window.start, p.window.end, p.window.speed));
	}
	for (const std::string& s : plan.swipes) log += L"  " + Debug::ToWideString(s.c_str()) + L" swipe: no slow window (a slow move already)\n";
	for (const Attack& a : attacks)
		if (a.refused) log += L"  " + Debug::ToWideString(a.timeline.c_str()) + L": its timeline file was refused, no slow window\n";
	Debug::Log(log);
	return true;
}

bool EnemyAttackSlowdown::ApplyOne(const std::string& path, const std::string& actorId, const std::vector<Attack>& attacks,
	const std::vector<std::vector<Window>>& own, size_t index, std::vector<std::string>& problems)
{
	const Plan plan = Place(path, actorId, attacks, own);
	if (!plan.problems.empty()) { problems.insert(problems.end(), plan.problems.begin(), plan.problems.end()); return false; }
	if (!plan.covers) { problems.push_back("it covers another actor's timelines now"); return false; }
	const Attack& a = attacks[index];
	std::wstring log = L"Enemy attack slowdown for the reloaded " + Debug::ToWideString(a.timeline.c_str()) + L":";
	for (const Placed& p : plan.windows)
	{
		if (p.attack != &a) continue;
		a.target->AddTrack(new PlaySpeedTrack(a.target, p.window.start, p.window.end, p.window.speed));
		log += L" " + Debug::ToWideString((p.hit + " slow " + Range(p.window.start, p.window.end) + " x" + Fmt(p.window.speed)).c_str());
	}
	Debug::Log(log + L"\n");
	return true;
}

std::vector<EnemyAttackSlowdown::Hit> EnemyAttackSlowdown::HitsOf(const TimelineFile::Doc& doc)
{
	std::vector<Hit> hits;
	for (const TimelineFile::Track& t : doc.tracks)
		if (t.kind == TimelineFile::Kind::Hitbox) hits.push_back({ t.id, t.start, t.end, t.swipe });
	return hits;
}

std::vector<EnemyAttackSlowdown::Window> EnemyAttackSlowdown::OwnWindowsOf(const TimelineFile::Doc& doc)
{
	std::vector<Window> windows;
	for (const TimelineFile::Track& t : doc.tracks)
		if (t.kind == TimelineFile::Kind::PlaySpeed) windows.push_back({ t.start, t.end, t.speed });
	return windows;
}
