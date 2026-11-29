#include "TimelineFile.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"
#include "../../Engine/Component/PlaySpeedTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Core/JsonStrict.h"
#include "../../Engine/Core/ResourceManager.h"
#include <algorithm>
#include <fstream>

using nlohmann::json;
using JsonStrict::Fmt;
using JsonStrict::Strict;

namespace
{
	constexpr int kVersion = 1;
	// a minute of timeline: far past any attack, short enough that a typo'd extra digit is caught
	constexpr int kMaxFrames = 3600;
	// slower than this an attack would look frozen; faster, its frames would be skipped
	constexpr float kSpeedMin = 0.05f, kSpeedMax = 10.0f;

	std::string Range(int s, int e) { return std::to_string(s) + "-" + std::to_string(e); }

	void Str(Strict& s, const json& o, const char* key, std::string& out, const std::string& where)
	{
		const json* v = s.Find(o, key, where);
		if (v == nullptr) return;
		if (!v->is_string() || v->get<std::string>().empty()) { s.problems.push_back(where + "." + key + " must be a name (text)"); return; }
		out = v->get<std::string>();
	}

	bool KindOf(const std::string& word, TimelineFile::Kind& kind)
	{
		for (TimelineFile::Kind k : { TimelineFile::Kind::Hitbox, TimelineFile::Kind::Tracking, TimelineFile::Kind::PlaySpeed })
			if (word == TimelineFile::KindName(k)) { kind = k; return true; }
		return false;
	}

	// Which value a track writes: two windows writing one value at once would leave only the one updated last
	// (the C++ timelines had the same rule, StateTimelineTrack). Every tracking behaviour moves the same body.
	std::string TargetOf(const TimelineFile::Track& t)
	{
		switch (t.kind)
		{
		case TimelineFile::Kind::Hitbox: return "hitbox \"" + t.hitbox + "\"";
		case TimelineFile::Kind::Tracking: return "the tracking (turn + slide)";
		default: return "the play speed";
		}
	}

	std::string TrackWhere(size_t i, const TimelineFile::Track& t)
	{
		return "tracks[" + std::to_string(i) + "]" + (t.id.empty() ? "" : " \"" + t.id + "\"");
	}

	void Refuse(const std::string& path, const std::vector<std::string>& problems)
	{
		std::wstring msg = L"TIMELINE REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, the timeline is not built):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
	}
}

const char* TimelineFile::KindName(Kind kind)
{
	switch (kind)
	{
	case Kind::Hitbox: return "hitbox";
	case Kind::Tracking: return "tracking";
	default: return "playSpeed";
	}
}

bool TimelineFile::Read(const std::string& path, Doc& doc, std::vector<std::string>& problems)
{
	doc = Doc{};
	const size_t before = problems.size();
	json j;
	{
		std::ifstream in(path);
		if (!in) { problems.push_back("cannot open the file"); return false; }
		j = json::parse(in, nullptr, false);
		if (j.is_discarded() || !j.is_object()) { problems.push_back("not a valid JSON object"); return false; }
	}
	Strict s{ problems };
	s.Keys(j, "file", { "version", "displayName", "length", "loop", "clips", "tracks" });
	int version = 0;
	s.Int(j, "version", version, kVersion, kVersion, "file");
	Str(s, j, "displayName", doc.displayName, "file");
	s.Int(j, "length", doc.length, 1, kMaxFrames, "file");
	JsonStrict::Bool(s, j, "loop", doc.loop, "file");
	const int length = doc.length > 0 ? doc.length : kMaxFrames; // the ranges below still check with a bad length

	if (const json* clips = s.Find(j, "clips", "file"))
	{
		if (!clips->is_array()) problems.push_back("clips must be a list");
		else for (size_t i = 0; i < clips->size(); ++i)
		{
			const json& c = (*clips)[i];
			const std::string where = "clips[" + std::to_string(i) + "]";
			if (!c.is_object()) { problems.push_back(where + " must be an object"); continue; }
			s.Keys(c, where, { "clip", "start", "clipIn", "clipOut" });
			Clip clip;
			Str(s, c, "clip", clip.clip, where);
			s.Int(c, "start", clip.start, 0, length - 1, where);
			s.Int(c, "clipIn", clip.clipIn, 0, kMaxFrames - 1, where);
			s.Int(c, "clipOut", clip.clipOut, clip.clipIn + 1, kMaxFrames, where);
			if (clip.clipOut > clip.clipIn && clip.End() > length)
				problems.push_back(where + " \"" + clip.clip + "\" ends on frame " + std::to_string(clip.End()) +
					", after the timeline's length " + std::to_string(length));
			doc.clips.push_back(clip);
		}
	}

	if (const json* tracks = s.Find(j, "tracks", "file"))
	{
		if (!tracks->is_array()) problems.push_back("tracks must be a list");
		else for (size_t i = 0; i < tracks->size(); ++i)
		{
			const json& t = (*tracks)[i];
			std::string where = "tracks[" + std::to_string(i) + "]";
			if (!t.is_object()) { problems.push_back(where + " must be an object"); continue; }
			Track track;
			// the type decides which keys the track may have: without a known one, checking them would only add
			// problems that are not there, so the track is skipped with this one
			auto type = t.find("type");
			if (type == t.end() || !type->is_string() || !KindOf(type->get<std::string>(), track.kind))
			{
				problems.push_back(where + ".type " + (type == t.end() ? std::string("is missing") : "= " + type->dump() + " is not a track type") +
					" (hitbox, tracking, playSpeed)");
				continue;
			}
			Str(s, t, "id", track.id, where);
			where = TrackWhere(i, track);
			if (track.kind == Kind::Hitbox) s.Keys(t, where, { "type", "id", "start", "end", "note", "hitbox", "swipe" });
			else if (track.kind == Kind::Tracking) s.Keys(t, where, { "type", "id", "start", "end", "note", "tracking" });
			else s.Keys(t, where, { "type", "id", "start", "end", "note", "speed" });
			s.Int(t, "start", track.start, 0, length - 1, where);
			s.Int(t, "end", track.end, track.start + 1, length, where);
			if (t.contains("note")) Str(s, t, "note", track.note, where);
			if (track.kind == Kind::Hitbox)
			{
				Str(s, t, "hitbox", track.hitbox, where);
				JsonStrict::Bool(s, t, "swipe", track.swipe, where);
			}
			else if (track.kind == Kind::Tracking) Str(s, t, "tracking", track.tracking, where);
			else s.Num(t, "speed", track.speed, kSpeedMin, kSpeedMax, where);
			for (const Track& other : doc.tracks)
				if (!track.id.empty() && other.id == track.id) problems.push_back(where + ": the id \"" + track.id + "\" is used twice");
			doc.tracks.push_back(track);
		}
		for (size_t a = 0; a < doc.tracks.size(); ++a)
			for (size_t b = a + 1; b < doc.tracks.size(); ++b)
			{
				const Track& x = doc.tracks[a];
				const Track& y = doc.tracks[b];
				if (TargetOf(x) == TargetOf(y) && x.start < y.end && y.start < x.end)
					problems.push_back(TrackWhere(b, y) + " (" + Range(y.start, y.end) + ") overlaps " + TrackWhere(a, x) + " (" +
						Range(x.start, x.end) + ") on " + TargetOf(x));
			}
	}
	return problems.size() == before;
}

bool TimelineFile::Check(const std::string& path, const Offer& offer, Doc& doc, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	Read(path, doc, problems);
	// what could be read is checked too, so a format problem and a name typo show in the same run; an empty name was
	// already reported by Read
	auto list = [](const std::vector<std::string>& names)
		{
			std::string text;
			for (const std::string& n : names) text += (text.empty() ? "" : ", ") + n;
			return text;
		};
	auto offered = [](const std::vector<std::string>& names, const std::string& name) { return std::find(names.begin(), names.end(), name) != names.end(); };
	for (size_t i = 0; i < doc.clips.size(); ++i)
	{
		const Clip& c = doc.clips[i];
		if (c.clip.empty()) continue;
		const std::string where = "clips[" + std::to_string(i) + "] \"" + c.clip + "\"";
		const int frames = offer.clipFrames != nullptr ? offer.clipFrames(c.clip) : -1;
		if (frames < 0) problems.push_back(where + ": is not one of this owner's clips");
		else if (c.clipOut > frames)
			problems.push_back(where + ".clipOut = " + std::to_string(c.clipOut) + ", but the clip has " + std::to_string(frames) + " frames");
	}
	for (size_t i = 0; i < doc.tracks.size(); ++i)
	{
		const Track& t = doc.tracks[i];
		const std::string where = TrackWhere(i, t);
		if (t.kind == Kind::Hitbox && !t.hitbox.empty() && !offered(offer.hitboxes, t.hitbox))
			problems.push_back(where + ".hitbox = \"" + t.hitbox + "\" is not one of this owner's hitboxes (" + list(offer.hitboxes) + ")");
		if (t.kind == Kind::Tracking && !t.tracking.empty() && !offered(offer.tracking, t.tracking))
			problems.push_back(where + ".tracking = \"" + t.tracking + "\" is not one of this owner's tracking behaviours (" + list(offer.tracking) + ")");
	}
	return problems.size() == before;
}

Timeline* TimelineFile::Load(const std::string& path, const Bindings& bindings, Doc& doc)
{
	Offer offer;
	for (const auto& [name, collider] : bindings.hitboxes) offer.hitboxes.push_back(name);
	for (const auto& [name, slot] : bindings.tracking) offer.tracking.push_back(name);
	offer.clipFrames = [](const std::string& clip)
		{
			const AnimationData* data = ResourceManager::GetInstance().FindAnimationData(clip);
			return data == nullptr || data->IsEmpty() ? -1 : (int)data->duration;
		};
	std::vector<std::string> problems;
	Check(path, offer, doc, problems);
	if (!doc.clips.empty() && bindings.animator == nullptr) problems.push_back("clips: this owner has no animator to play them");
	if (!problems.empty()) { Refuse(path, problems); return nullptr; }

	auto hitbox = [&](const std::string& name) { for (const auto& [n, c] : bindings.hitboxes) if (n == name) return c; return (BaseCollider*)nullptr; };
	auto tracking = [&](const std::string& name) { for (const auto& [n, s] : bindings.tracking) if (n == name) return s; return Slot{}; };
	Timeline* timeline = new Timeline(doc.length);
	timeline->isLooping = doc.loop;
	for (const Track& t : doc.tracks)
	{
		if (t.kind == Kind::Hitbox)
		{
			BaseCollider* box = hitbox(t.hitbox);
			timeline->AddTrack(new StateTimelineTrack<bool>(t.start, t.end, true, false, [box](const bool& enabled) { box->SetEnable(enabled); }));
		}
		else if (t.kind == Kind::Tracking)
		{
			const Slot slot = tracking(t.tracking);
			timeline->AddTrack(new InterpolationTimelineTrack(t.start, t.end, slot.apply, slot.reset));
		}
		else timeline->AddTrack(new PlaySpeedTrack(timeline, t.start, t.end, t.speed));
	}
	std::wstring clipsLog;
	if (!doc.clips.empty())
	{
		AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(bindings.animator);
		for (const Clip& c : doc.clips)
		{
			const AnimationData* data = ResourceManager::GetInstance().FindAnimationData(c.clip);
			animTrack->AddClip(data, c.start, c.clipIn, c.clipOut);
			// the clip's own length next to the frames used, so a file that stops short of a clip's end shows in the log
			clipsLog += L" " + Debug::ToWideString((c.clip + "[" + Range(c.clipIn, c.clipOut) + " of " + std::to_string((int)data->duration) + "]").c_str());
		}
		timeline->AddTrack(animTrack);
	}
	std::wstring log = L"Timeline " + Debug::ToWideString(path.c_str()) + L": " + std::to_wstring(doc.length) + L" frames, " +
		std::to_wstring(doc.clips.size()) + L" clips, tracks";
	for (const Track& t : doc.tracks)
		log += L" " + Debug::ToWideString((t.id + "[" + KindName(t.kind) + " " + Range(t.start, t.end) +
			(t.kind == Kind::PlaySpeed ? " x" + Fmt(t.speed) : "") + "]").c_str());
	Debug::Log(log + L"\n  clips" + clipsLog + L"\n");
	return timeline;
}
