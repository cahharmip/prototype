#include "TimelineFile.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"
#include "../../Engine/Component/EventTimelineTrack.h"
#include "../../Engine/Component/PlaySpeedTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Core/JsonStrict.h"
#include "../../Engine/Core/ResourceManager.h"
#include <algorithm>
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

using nlohmann::json;
using JsonStrict::Fmt;
using JsonStrict::Strict;

namespace
{
	constexpr int kVersion = 1;
	using namespace TimelineFile::Limits;

	std::string Range(int s, int e) { return std::to_string(s) + "-" + std::to_string(e); }

	void Str(Strict& s, const json& o, const char* key, std::string& out, const std::string& where)
	{
		const json* v = s.Find(o, key, where);
		if (v == nullptr) return;
		if (!v->is_string() || v->get<std::string>().empty()) { s.problems.push_back(where + "." + key + " must be a name (text)"); return; }
		out = v->get<std::string>();
	}

	bool TypeOf(const std::string& word, TimelineFile::Type& type)
	{
		for (TimelineFile::Type candidate : { TimelineFile::Type::Hitbox, TimelineFile::Type::Tracking, TimelineFile::Type::PlaySpeed,
			TimelineFile::Type::Param, TimelineFile::Type::Vfx, TimelineFile::Type::BodyReaction })
			if (word == TimelineFile::TypeName(candidate)) { type = candidate; return true; }
		return false;
	}

	// Which value a track writes: two windows writing one value at once would leave only the one updated last
	// (the C++ timelines had the same rule, StateTimelineTrack). Every tracking motion moves the same body.
	std::string TargetOf(const TimelineFile::Track& t)
	{
		switch (t.type)
		{
		case TimelineFile::Type::Hitbox: return "hitbox \"" + t.hitbox + "\"";
		case TimelineFile::Type::Tracking: return "the tracking (turn + slide)";
		case TimelineFile::Type::Param: return "param \"" + t.param + "\"";
		case TimelineFile::Type::Vfx: return "vfx bar \"" + t.id + "\""; // effects may overlap each other: each bar is its own
		case TimelineFile::Type::BodyReaction: return "the body reaction (one pose at a time)";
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

	bool ReadFile(const std::string& path, std::string& text)
	{
		std::ifstream in(path, std::ios::binary);
		if (!in) return false;
		std::ostringstream all;
		all << in.rdbuf();
		text = all.str();
		return true;
	}

	// the shortest text that reads back as the same float, with a decimal point so a reader sees a number, not a count
	std::string Number(float x)
	{
		char b[32] = {};
		for (int digits = 6; digits <= 9; ++digits)
		{
			snprintf(b, sizeof(b), "%.*g", digits, x);
			if (std::strtof(b, nullptr) == x) break;
		}
		std::string s = b;
		if (s.find_first_of(".eE") == std::string::npos) s += ".0";
		return s;
	}
	std::string Text(const std::string& s) { return json(s).dump(); }

	void CheckNames(const TimelineFile::Offer& offer, const TimelineFile::Doc& doc, std::vector<std::string>& problems)
	{
		// what could be read is checked too, so a format problem and a name typo show in the same run; an empty name
		// was already reported by the read
		auto list = [](const std::vector<std::string>& names)
			{
				std::string text;
				for (const std::string& n : names) text += (text.empty() ? "" : ", ") + n;
				return text;
			};
		auto offered = [](const std::vector<std::string>& names, const std::string& name) { return std::find(names.begin(), names.end(), name) != names.end(); };
		for (size_t i = 0; i < doc.clips.size(); ++i)
		{
			const TimelineFile::Clip& c = doc.clips[i];
			if (c.clip.empty()) continue;
			const std::string where = "clips[" + std::to_string(i) + "] \"" + c.clip + "\"";
			const int frames = offer.clipFrames != nullptr ? offer.clipFrames(c.clip) : -1;
			if (frames < 0) problems.push_back(where + ": is not one of this owner's clips");
			else if (c.clipOut > frames)
				problems.push_back(where + ".clipOut = " + std::to_string(c.clipOut) + ", but the clip has " + std::to_string(frames) + " frames");
		}
		for (size_t i = 0; i < doc.tracks.size(); ++i)
		{
			const TimelineFile::Track& t = doc.tracks[i];
			const std::string where = TrackWhere(i, t);
			if (t.type == TimelineFile::Type::Hitbox && !t.hitbox.empty() && !offered(offer.hitboxes, t.hitbox))
				problems.push_back(where + ".hitbox = \"" + t.hitbox + "\" is not one of this actor's attack colliders (" + list(offer.hitboxes) + ")");
			if (t.type == TimelineFile::Type::Tracking && !t.tracking.empty() && !offered(offer.tracking, t.tracking))
				problems.push_back(where + ".tracking = \"" + t.tracking + "\" is not a registered motion (" + list(offer.tracking) + ")");
			if (t.type == TimelineFile::Type::Vfx && !t.effect.empty() && !offered(offer.vfx, t.effect))
				problems.push_back(where + ".effect = \"" + t.effect + "\" is not an effect this owner can play (" +
					(offer.vfx.empty() ? std::string("it plays none") : list(offer.vfx)) + ")");
			if (t.type == TimelineFile::Type::BodyReaction && !t.reaction.empty() && !offered(offer.reactions, t.reaction))
				problems.push_back(where + ".reaction = \"" + t.reaction + "\" is not a body reaction this owner plays (" +
					(offer.reactions.empty() ? std::string("it has none") : list(offer.reactions)) + ")");
			if (t.type == TimelineFile::Type::Param && !t.param.empty() && !offered(offer.params, t.param))
				problems.push_back(where + ".param = \"" + t.param + "\" is not an on / off param of the states that play this timeline (" +
					(offer.params.empty() ? std::string("they declare none") : list(offer.params)) + ")");
		}
	}

	// A held motion's window (MotionDef::held): it runs on every frame of the timeline with t held at 0 before the
	// window and 1 after it, and forgets only when the timeline starts again or is left (Timeline::Reset /
	// OnChangeTimeline), never on a frame outside the window as the interpolation track does.
	class HeldMotionTrack : public ITimelineTrack
	{
	public:
		HeldMotionTrack(int start, int end, std::function<void(float)> apply, std::function<void()> reset)
			: m_apply(std::move(apply)), m_reset(std::move(reset))
		{
			startFrame = start;
			endFrame = end;
		}
		void Update(int frame) override { UpdateAt((float)frame); }
		void UpdateAt(float frame) override
		{
			const float start = (float)startFrame, end = (float)endFrame;
			m_apply(std::clamp((frame - start) / (end - start), 0.0f, 1.0f));
		}
		void Reset() override { m_reset(); }
	private:
		std::function<void(float)> m_apply;
		std::function<void()> m_reset;
	};
}

const char* TimelineFile::TypeName(Type type)
{
	switch (type)
	{
	case Type::Hitbox: return "hitbox";
	case Type::Tracking: return "tracking";
	case Type::Param: return "param";
	case Type::Vfx: return "vfx";
	case Type::BodyReaction: return "bodyReaction";
	default: return "playSpeed";
	}
}

std::vector<std::string> TimelineFile::VfxNames()
{
	const std::string ext = ".vfx.json";
	std::vector<std::string> names;
	std::error_code ec;
	for (const auto& entry : std::filesystem::directory_iterator(kVfxFolder, ec))
	{
		const std::string file = entry.path().filename().string();
		if (file.size() > ext.size() && file.compare(file.size() - ext.size(), ext.size(), ext) == 0) names.push_back(file.substr(0, file.size() - ext.size()));
	}
	std::sort(names.begin(), names.end());
	return names;
}

bool TimelineFile::Read(const std::string& path, Doc& doc, std::vector<std::string>& problems)
{
	doc = Doc{};
	std::string text;
	if (!ReadFile(path, text)) { problems.push_back("cannot open the file"); return false; }
	return Parse(text, doc, problems);
}

bool TimelineFile::Parse(const std::string& text, Doc& doc, std::vector<std::string>& problems)
{
	doc = Doc{};
	const size_t before = problems.size();
	const json j = json::parse(text, nullptr, false);
	if (j.is_discarded() || !j.is_object()) { problems.push_back("not a valid JSON object"); return false; }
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
			if (type == t.end() || !type->is_string() || !TypeOf(type->get<std::string>(), track.type))
			{
				problems.push_back(where + ".type " + (type == t.end() ? std::string("is missing") : "= " + type->dump() + " is not a track type") +
					" (hitbox, tracking, playSpeed, param, vfx, bodyReaction)");
				continue;
			}
			Str(s, t, "id", track.id, where);
			where = TrackWhere(i, track);
			if (track.type == Type::Hitbox) s.Keys(t, where, { "type", "id", "start", "end", "note", "hitbox" });
			else if (track.type == Type::Tracking) s.Keys(t, where, { "type", "id", "start", "end", "note", "tracking", "reach", "warpGain", "maxStep" });
			else if (track.type == Type::Param) s.Keys(t, where, { "type", "id", "start", "end", "note", "param" });
			else if (track.type == Type::Vfx) s.Keys(t, where, { "type", "id", "start", "end", "note", "effect", "offsetY", "scale" });
			else if (track.type == Type::BodyReaction) s.Keys(t, where, { "type", "id", "start", "end", "note", "reaction" });
			else s.Keys(t, where, { "type", "id", "start", "end", "note", "speed" });
			s.Int(t, "start", track.start, 0, length - 1, where);
			s.Int(t, "end", track.end, track.start + 1, length, where);
			if (t.contains("note")) Str(s, t, "note", track.note, where);
			if (track.type == Type::Hitbox)
			Str(s, t, "hitbox", track.hitbox, where);
			else if (track.type == Type::Tracking)
			{
				Str(s, t, "tracking", track.tracking, where);
				s.Num(t, "reach", track.reach.reach, kReachMin, kReachMax, where);
				s.Num(t, "warpGain", track.reach.warpGain, kWarpGainMin, kWarpGainMax, where);
				s.Num(t, "maxStep", track.reach.maxStep, kMaxStepMin, kMaxStepMax, where);
			}
			else if (track.type == Type::Param) Str(s, t, "param", track.param, where);
			else if (track.type == Type::BodyReaction) Str(s, t, "reaction", track.reaction, where);
			else if (track.type == Type::Vfx)
			{
				Str(s, t, "effect", track.effect, where);
				// optional: an effect at the feet at its own size is the usual case
				if (t.contains("offsetY")) s.Num(t, "offsetY", track.offsetY, kVfxOffsetMin, kVfxOffsetMax, where);
				if (t.contains("scale")) s.Num(t, "scale", track.scale, kVfxScaleMin, kVfxScaleMax, where);
			}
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
	CheckNames(offer, doc, problems);
	return problems.size() == before;
}

bool TimelineFile::CheckText(const std::string& text, const Offer& offer, Doc& doc, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	Parse(text, doc, problems);
	CheckNames(offer, doc, problems);
	return problems.size() == before;
}

std::string TimelineFile::ToText(const Doc& doc)
{
	auto i = [](int x) { return std::to_string(x); };
	std::string out = "{\n";
	out += "  \"version\": " + i(kVersion) + ",\n";
	out += "  \"displayName\": " + Text(doc.displayName) + ",\n";
	out += "  \"length\": " + i(doc.length) + ",\n";
	out += std::string("  \"loop\": ") + (doc.loop ? "true" : "false") + ",\n";
	out += "  \"clips\": [";
	for (size_t k = 0; k < doc.clips.size(); ++k)
	{
		const Clip& c = doc.clips[k];
		out += std::string(k == 0 ? "\n" : ",\n") + "    { \"clip\": " + Text(c.clip) + ", \"start\": " + i(c.start) + ", \"clipIn\": " + i(c.clipIn) +
			", \"clipOut\": " + i(c.clipOut) + " }";
	}
	out += doc.clips.empty() ? "],\n" : "\n  ],\n";
	out += "  \"tracks\": [";
	for (size_t k = 0; k < doc.tracks.size(); ++k)
	{
		const Track& t = doc.tracks[k];
		out += std::string(k == 0 ? "\n" : ",\n") + "    { \"type\": " + Text(TypeName(t.type)) + ", \"id\": " + Text(t.id);
		if (t.type == Type::Hitbox) out += ", \"hitbox\": " + Text(t.hitbox);
		if (t.type == Type::Tracking) out += ", \"tracking\": " + Text(t.tracking);
		if (t.type == Type::Param) out += ", \"param\": " + Text(t.param);
		if (t.type == Type::Vfx) out += ", \"effect\": " + Text(t.effect);
		if (t.type == Type::BodyReaction) out += ", \"reaction\": " + Text(t.reaction);
		out += ", \"start\": " + i(t.start) + ", \"end\": " + i(t.end);
		if (t.type == Type::Vfx) out += ", \"offsetY\": " + Number(t.offsetY) + ", \"scale\": " + Number(t.scale);
		if (t.type == Type::Tracking)
			out += ", \"reach\": " + Number(t.reach.reach) + ", \"warpGain\": " + Number(t.reach.warpGain) + ", \"maxStep\": " + Number(t.reach.maxStep);
		if (t.type == Type::PlaySpeed) out += ", \"speed\": " + Number(t.speed);
		if (!t.note.empty()) out += ",\n      \"note\": " + Text(t.note);
		out += " }";
	}
	out += doc.tracks.empty() ? "]\n" : "\n  ]\n";
	out += "}\n";
	return out;
}

Timeline* TimelineFile::Build(const std::string& path, const Bindings& bindings, Doc& doc, std::vector<std::string>& problems)
{
	Offer offer;
	for (const auto& [name, collider] : bindings.hitboxes) offer.hitboxes.push_back(name);
	if (bindings.motions != nullptr) offer.tracking = MotionRegistry::IdsFor(bindings.motions->Turner() != nullptr);
	for (const auto& [name, write] : bindings.params) offer.params.push_back(name);
	if (bindings.vfx) offer.vfx = VfxNames();
	offer.reactions = bindings.reactions.names;
	offer.clipFrames = [](const std::string& clip)
		{
			const AnimationData* data = ResourceManager::GetInstance().FindAnimationData(clip);
			return data == nullptr || data->IsEmpty() ? -1 : (int)data->duration;
		};
	const size_t before = problems.size();
	Check(path, offer, doc, problems);
	if (!doc.clips.empty() && bindings.animator == nullptr) problems.push_back("clips: this owner has no animator to play them");
	// the names passed the check against the registry's list; the lookups that build the tracks are guarded too, so a
	// registry that changed in between refuses the file instead of building a track with no motion
	for (size_t i = 0; i < doc.tracks.size() && problems.size() == before; ++i)
		if (doc.tracks[i].type == Type::Tracking && (bindings.motions == nullptr || MotionRegistry::Find(doc.tracks[i].tracking) == nullptr))
			problems.push_back(TrackWhere(i, doc.tracks[i]) + ": no registered motion \"" + doc.tracks[i].tracking + "\" for this owner");
	if (problems.size() != before) return nullptr;

	auto hitbox = [&](const std::string& name) { for (const auto& [n, c] : bindings.hitboxes) if (n == name) return c; return (BaseCollider*)nullptr; };
	auto param = [&](const std::string& name) { for (const auto& [n, w] : bindings.params) if (n == name) return w; return std::function<void(bool)>(); };
	Timeline* timeline = new Timeline(doc.length);
	timeline->isLooping = doc.loop;
	for (const Track& t : doc.tracks)
	{
		if (t.type == Type::Hitbox)
		{
			BaseCollider* box = hitbox(t.hitbox);
			timeline->AddTrack(new StateTimelineTrack<bool>(t.start, t.end, true, false, [box](const bool& enabled) { box->SetEnable(enabled); }));
		}
		else if (t.type == Type::Param) timeline->AddTrack(new StateTimelineTrack<bool>(t.start, t.end, true, false, param(t.param)));
		else if (t.type == Type::Vfx)
		{
			auto play = bindings.vfx;
			const std::string effect = t.effect;
			const float offsetY = t.offsetY, scale = t.scale;
			timeline->AddTrack(new EventTimelineTrack(t.start, t.end, [play, effect, offsetY, scale] { play(effect, offsetY, scale); }, nullptr));
		}
		else if (t.type == Type::Tracking)
		{
			// found above; it gets the window's own numbers and its state on this owner (shared by its memory key)
			const MotionDef* motion = MotionRegistry::Find(t.tracking);
			MotionOwner* owner = bindings.motions;
			MotionState* state = &motion->StateOn(*owner);
			const Reach reach = t.reach;
			auto apply = motion->apply;
			auto reset = motion->reset;
			auto run = [apply, owner, state, reach](float x) { apply(*owner, *state, x, reach); };
			auto forget = [reset, owner, state] { reset(*owner, *state); };
			if (motion->held) timeline->AddTrack(new HeldMotionTrack(t.start, t.end, run, forget));
			else timeline->AddTrack(new InterpolationTimelineTrack(t.start, t.end, run, forget));
		}
		else if (t.type == Type::BodyReaction)
		{
			// the reactions decide how long they run; the file's window is the most they may take
			const Bindings::Reactions& reactions = bindings.reactions;
			const int end = (std::min)(t.end, t.start + (std::max)(1, reactions.frames(t.reaction)));
			auto apply = reactions.apply;
			const std::string reaction = t.reaction;
			timeline->AddTrack(new InterpolationTimelineTrack(t.start, end, [apply, reaction](float progress) { apply(reaction, progress); }, reactions.clear));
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
		log += L" " + Debug::ToWideString((t.id + "[" + TypeName(t.type) + " " + Range(t.start, t.end) +
			(t.type == Type::PlaySpeed ? " x" + Fmt(t.speed) : "") + "]").c_str());
	Debug::Log(log + L"\n  clips" + clipsLog + L"\n");
	return timeline;
}

Timeline* TimelineFile::Load(const std::string& path, const Bindings& bindings, Doc& doc)
{
	std::vector<std::string> problems;
	Timeline* timeline = Build(path, bindings, doc, problems);
	if (timeline == nullptr) Refuse(path, problems);
	return timeline;
}
