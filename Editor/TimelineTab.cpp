#include "TimelineTab.h"
#include "ActorPicker.h"
#include "EditorStyle.h"
#include "../Game/Timeline/ActorTimelines.h"
#include "../Game/Actor/Runtime/Motion.h"
#include "../Engine/Core/JsonUtil.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace
{
	using TimelineFile::Clip;
	using TimelineFile::Doc;
	using TimelineFile::Kind;
	using TimelineFile::Track;
	using namespace TimelineFile::Limits;

	constexpr float kListWidth = 300.0f;   // the attack list on the left
	constexpr float kSideWidth = 450.0f;   // the preview + the selected bar's panel on the right; the lanes take the rest
	constexpr float kPreviewHeight = 380.0f;
	constexpr float kPanelGap = 1.0f;
	constexpr float kLabelWidth = 190.0f;  // the lane names column
	constexpr float kRulerHeight = 30.0f;
	constexpr float kLaneHeight = 30.0f;
	constexpr float kSectionHeight = 30.0f;
	constexpr float kBarInset = 4.0f;      // a bar's gap to its lane's edges
	constexpr float kRounding = 4.0f;
	constexpr float kMinLabelSpacing = 46.0f; // pixels between two ruler numbers
	constexpr float kMinTextWidth = 24.0f;    // a bar narrower than this shows no text (only its tooltip)
	constexpr float kEdgeGrab = 6.0f;      // pixels at a bar's ends that resize it instead of moving it
	constexpr float kBarAlpha = 0.88f;
	constexpr float kFadeAlpha = 0.42f;    // the part of a clip that crossfades in from the one before it
	constexpr float kTrimAlpha = 0.16f;    // the cut-off rest of a trimmed clip, behind its bar
	constexpr float kHoverLineAlpha = 0.45f;
	constexpr float kRulerRoom = 0.12f;    // the ruler runs this far past the length, so a clip can be dragged past it
	constexpr size_t kUndoSteps = 200;
	constexpr int kNewBarFrames = 10;      // a new bar's length
	// how much a number moves per pixel dragged on its field
	constexpr float kReachDragStep = 0.01f, kGainDragStep = 0.005f, kStepDragStep = 0.005f, kSpeedDragStep = 0.01f;

	// one colour per kind of lane, from the editor palette, so a lane's kind reads before its name
	const ImVec4& ColourOf(Kind kind)
	{
		switch (kind)
		{
		case Kind::Hitbox: return EditorStyle::kChipMode; // not the error red: a hitbox is not a problem
		case Kind::Tracking: return EditorStyle::kChipAttribute;
		case Kind::Param: return EditorStyle::kChipCurrent; // a value of the current state, as in the Behavior tab
		default: return EditorStyle::kChipEffect;
		}
	}
	const ImVec4& kClipColour = EditorStyle::kAccent;
	const ImVec4& kAddedColour = EditorStyle::kWarn; // windows the game adds at load, not written in the file
	const ImVec4& kPlayheadColour = EditorStyle::kBad;

	const char* KindLabel(Kind kind)
	{
		switch (kind)
		{
		case Kind::Hitbox: return "Hitbox (attack box on)";
		case Kind::Tracking: return "Tracking (moves toward the target)";
		case Kind::Param: return "State value on";
		default: return "Play speed";
		}
	}

	std::string Frames(int s, int e) { return "frames " + std::to_string(s) + "-" + std::to_string(e) + " (" + std::to_string(e - s) + " f)"; }
	std::string Speed(float x) { char b[32]; snprintf(b, sizeof(b), "x%g", x); return b; }
	std::string Metres(float x) { char b[32]; snprintf(b, sizeof(b), "%.2f m", x); return b; }

	const char* ClipFileOf(const ActorBody::BodyDef& body, const std::string& clip)
	{
		for (const ActorBody::ClipDef& c : body.clips) if (clip == c.id) return c.file.c_str();
		return nullptr;
	}

	int ClipsEnd(const Doc& d)
	{
		int end = 0;
		for (const Clip& c : d.clips) end = (std::max)(end, c.End());
		return end;
	}

	// the clip that `index` crossfades in from: the latest-starting earlier clip still playing at its start
	int FadeFrom(const Doc& d, size_t index)
	{
		const Clip& c = d.clips[index];
		int best = -1;
		for (size_t i = 0; i < d.clips.size(); ++i)
		{
			const Clip& o = d.clips[i];
			if (i == index || o.start >= c.start || o.End() <= c.start) continue;
			if (best < 0 || o.start > d.clips[best].start) best = (int)i;
		}
		return best;
	}

	std::string UniqueId(const Doc& d, const char* base)
	{
		for (int i = 1; ; ++i)
		{
			const std::string id = base + std::to_string(i);
			if (std::none_of(d.tracks.begin(), d.tracks.end(), [&](const Track& t) { return t.id == id; })) return id;
		}
	}

	// every string in a JSON value, for the hit names other files use
	void Strings(const nlohmann::json& j, std::vector<std::string>& out)
	{
		if (j.is_string()) out.push_back(j.get<std::string>());
		else if (j.is_array() || j.is_object()) for (const auto& v : j) Strings(v, out);
	}

	// std::clamp with bounds that can cross (a bar that starts past a shortened length, a clip whose .anim is gone):
	// the low bound wins, and the file check reports what is out of range, instead of an invalid-bounds assert
	int Within(int v, int lo, int hi) { return std::clamp(v, lo, (std::max)(lo, hi)); }

	// a text field on a std::string, any length (ImGui grows the string through the resize callback)
	bool InputString(const char* id, const char* hint, std::string& text)
	{
		auto grow = [](ImGuiInputTextCallbackData* d)
			{
				if (d->EventFlag == ImGuiInputTextFlags_CallbackResize)
				{
					std::string* s = (std::string*)d->UserData;
					s->resize((size_t)d->BufTextLen);
					d->Buf = s->data();
				}
				return 0;
			};
		return ImGui::InputTextWithHint(id, hint, text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, grow, &text);
	}

	int RulerStep(float pixelsPerFrame)
	{
		for (int step : { 1, 2, 5, 10, 20, 25, 50, 100, 200, 500 })
			if (step * pixelsPerFrame >= kMinLabelSpacing) return step;
		return 1000;
	}

	bool BeginPanel(const char* id, ImVec2 pos, ImVec2 size, bool background)
	{
		ImGui::SetNextWindowPos(pos);
		ImGui::SetNextWindowSize(size);
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoBringToFrontOnFocus | (background ? 0 : ImGuiWindowFlags_NoBackground);
		return ImGui::Begin(id, nullptr, flags);
	}
}

void TimelineTab::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, ActorWorkspace* workspace)
{
	m_ws = workspace;
	m_preview.Init(device, context, renderer);
	FollowSelection();
}

void TimelineTab::SelectActor(const std::string& actorId)
{
	m_ws->Select(actorId);
	FollowSelection();
}

namespace
{
	std::filesystem::file_time_type SaveTimeOf(const std::string& file)
	{
		std::error_code ec;
		const auto t = file.empty() ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(file, ec);
		return ec ? std::filesystem::file_time_type{} : t;
	}

	int DirtyIn(const std::vector<TimelineTab::Entry>& list)
	{
		return (int)std::count_if(list.begin(), list.end(), [](const TimelineTab::Entry& e) { return e.Dirty(); });
	}
}

void TimelineTab::DropGoneActors()
{
	for (auto k = m_kept.begin(); k != m_kept.end();)
	{
		if (m_ws->Find(k->first) >= 0) { ++k; continue; }
		const int dirty = DirtyIn(k->second.entries);
		if (dirty > 0)
			Debug::Log(Debug::ToWideString(("Timeline tab: actor \"" + k->first + "\" left the actor folder: its unsaved timelines (" + std::to_string(dirty) +
				") have no actor to be saved for and were dropped\n").c_str()));
		k = m_kept.erase(k);
	}
}

void TimelineTab::FollowSelection()
{
	DropGoneActors(); // an editor Reload or the undo of an add can take an actor away
	const int a = m_ws->Selected();
	const std::string id = a >= 0 ? m_ws->At(a).Id() : std::string();
	// an actor added in the Actor tab and not saved yet has no file: no body to read (the game has none either)
	const std::string file = a >= 0 && m_ws->At(a).OnDisk() ? m_ws->At(a).path : std::string();
	if (m_followed && id == m_actorId)
	{
		// its file saved (the Actor tab's Save, or outside the editor): the body is read again and the timelines are
		// checked against it, as the game would load them now
		if (file != m_actorFile || SaveTimeOf(file) != m_actorSaveTime) { m_actorFile = file; Reload(); }
		return;
	}
	// the list on screen is kept whole, not only its unsaved files: picked again, it opens on the file it showed
	if (m_followed) m_kept[m_actorId] = { std::move(m_entries), m_selected };
	m_followed = true;
	m_entries.clear();
	m_selected = 0;
	if (auto k = m_kept.find(id); k != m_kept.end())
	{
		m_entries = std::move(k->second.entries);
		m_selected = k->second.selected;
		m_kept.erase(k);
	}
	m_actorId = id;
	m_actorFile = file;
	m_track = m_clip = -1;
	m_frame = 0;
	m_frameAccum = 0.0f;
	m_playing = false;
	EndDrag();
	Reload(); // the files may have changed while another actor was on screen; its unsaved changes stay
}

void TimelineTab::ReadBody()
{
	// the actor's body as the game reads it (same parser): its clips are what a file may name, its attack colliders
	// the boxes (the registry's motions are the tracking)
	std::vector<std::string> problems;
	m_body = {};
	m_actorJson = nlohmann::json();
	m_offer = ActorTimelines::OfferOf(m_body, m_actorId);
	m_actorSaveTime = SaveTimeOf(m_actorFile);
	if (m_actorFile.empty()) return; // no actor, or one never saved: nothing is refused, the tab lists none
	{
		std::ifstream in(m_actorFile, std::ios::binary);
		m_actorJson = nlohmann::json::parse(in, nullptr, false); // a broken file: no state plays anything (the Actor tab says why)
	}
	if (!ActorBody::ParseBodyFile(m_actorFile, m_body, problems))
	{
		std::wstring msg = L"TIMELINE TAB: the body of \"" + Debug::ToWideString(m_actorId.c_str()) + L"\" (" + Debug::ToWideString(m_actorFile.c_str()) +
			L") is refused (" + std::to_wstring(problems.size()) + L" problems), no clip or collider is known:\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		m_body = {};
	}
	m_offer = ActorTimelines::OfferOf(m_body, m_actorId);
}

TimelineFile::Offer TimelineTab::OfferFor(const std::string& name) const
{
	TimelineFile::Offer offer = m_offer;
	offer.params = ActorTimelines::ParamsFor(m_actorJson, name);
	return offer;
}

void TimelineTab::Reload()
{
	ReadBody(); // the actor file may have changed since the last load, like the attack files
	const std::string keep = Selected() != nullptr ? Selected()->name : "";
	std::vector<Entry> old;
	old.swap(m_entries);
	int kept = 0;
	for (const std::string& name : m_actorId.empty() ? std::vector<std::string>{} : ActorTimelines::NamesOf(m_actorId))
	{
		Entry e;
		e.name = name;
		e.path = ActorTimelines::PathOf(m_actorId, name);
		TimelineFile::Check(e.path, OfferFor(name), e.disk, e.diskProblems);
		e.diskText = TimelineFile::ToText(e.disk);
		e.doc = e.disk;
		for (Entry& o : old)
			if (o.name == e.name && o.Dirty()) { e.doc = o.doc; e.undo = o.undo; ++kept; } // unsaved work is never dropped by a reload
		e.text = TimelineFile::ToText(e.doc);
		e.committed = e.doc;
		m_entries.push_back(e);
	}
	// a new timeline not saved yet has no file to read back: it stays as it is
	for (Entry& o : old)
		if (o.diskText.empty() && o.Dirty() && std::none_of(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.name == o.name; }))
			m_entries.push_back(o);
	m_tuningTexts.clear();
	std::error_code ec;
	for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(EnemyAttackSlowdown::kPath).parent_path(), ec))
	{
		if (file.path().extension() != ".json") continue;
		std::ifstream in(file.path());
		const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
		if (j.is_discarded()) continue; // that file's own loader reports it
		// a file about another actor's timelines names none of this actor's hits
		if (const std::string whose = ActorTimelines::ActorOfTuning(j); !whose.empty() && whose != m_actorId) continue;
		std::vector<std::string> texts;
		Strings(j, texts);
		for (const std::string& t : texts) m_tuningTexts.push_back({ file.path().generic_string(), t });
	}
	m_selected = 0;
	if (!keep.empty()) Select(keep);
	for (Entry& e : m_entries) Refresh(e);
	// an actor with no timelines still gets its (empty) plan: none of another actor's wind-ups is left over
	ReadSlowdownFile();
	PlaceSlowWindows();
	m_status = "Read " + std::to_string(m_entries.size()) + " timeline files of " + (m_actorId.empty() ? "no actor" : m_actorId) + (kept > 0 ? ", " + std::to_string(kept) + " with unsaved changes kept" : "");
}

void TimelineTab::ReadSlowdownFile()
{
	std::error_code ec;
	const auto stamp = std::filesystem::last_write_time(EnemyAttackSlowdown::kPath, ec);
	if (!ec && m_slowdownReadable && stamp == m_slowdownStamp) return;
	std::ifstream in(EnemyAttackSlowdown::kPath, std::ios::binary);
	std::ostringstream text;
	if (in) text << in.rdbuf();
	m_slowdownReadable = (bool)in;
	m_slowdownText = text.str();
	m_slowdownStamp = stamp;
}

void TimelineTab::PlaceSlowWindows()
{
	// the slow wind-ups, placed by the game's own rule from the docs' hitbox and play-speed windows
	m_attacks.clear();
	std::vector<std::vector<EnemyAttackSlowdown::Window>> own;
	for (const Entry& e : m_entries)
	{
		const bool refused = !e.Editable();
		m_attacks.push_back({ e.name, nullptr, refused ? std::vector<EnemyAttackSlowdown::Hit>{} : EnemyAttackSlowdown::HitsOf(e.doc), refused });
		own.push_back(refused ? std::vector<EnemyAttackSlowdown::Window>{} : EnemyAttackSlowdown::OwnWindowsOf(e.doc));
	}
	std::vector<std::pair<std::string, const Doc*>> docs;
	for (const Entry& e : m_entries) if (e.Editable()) docs.push_back({ e.name, &e.doc });
	m_slow = EnemyAttackSlowdown::PlaceText(m_slowdownReadable, SyncedSlowdownText(docs), m_actorId, m_attacks, own);
}

std::vector<std::string> TimelineTab::ProblemsOf(const Entry& e) const
{
	std::vector<std::string> problems;
	// 1. the file, through the game's own check, on the exact text Save would write
	TimelineFile::Doc read;
	TimelineFile::CheckText(TimelineFile::ToText(e.doc), OfferFor(e.name), read, problems);
	if (!problems.empty()) return problems;

	// 2. enemy_attacks.json against this doc and the OTHER attacks as the game will read them (their files on disk)
	std::vector<EnemyAttackSlowdown::Attack> attacks;
	std::vector<std::vector<EnemyAttackSlowdown::Window>> own;
	for (const Entry& o : m_entries)
	{
		const Doc& d = &o == &e ? e.doc : o.disk;
		const bool refused = &o != &e && !o.diskProblems.empty();
		attacks.push_back({ o.name, nullptr, refused ? std::vector<EnemyAttackSlowdown::Hit>{} : EnemyAttackSlowdown::HitsOf(d), refused });
		own.push_back(refused ? std::vector<EnemyAttackSlowdown::Window>{} : EnemyAttackSlowdown::OwnWindowsOf(d));
	}
	// with this doc's hit lines as Save will write them (its bars decide which lines exist)
	const EnemyAttackSlowdown::Plan plan = EnemyAttackSlowdown::PlaceText(m_slowdownReadable, SyncedSlowdownText({ { e.name, &e.doc } }), m_actorId, attacks, own);
	for (const std::string& p : plan.problems)
		problems.push_back(std::string(EnemyAttackSlowdown::kPath) + ": " + p + " (every hit needs its line there)");

	// 3. a hit other data names ("<attack>.<hit>": the Director's rows, the impacts) must still exist, or the game
	// refuses that file at its next start
	const std::string prefix = e.name + ".";
	for (const auto& [file, n] : m_tuningTexts)
	{
		if (n.rfind(prefix, 0) != 0) continue;
		const std::string hit = n.substr(prefix.size());
		const bool has = std::any_of(e.doc.tracks.begin(), e.doc.tracks.end(), [&](const Track& t) { return t.kind == Kind::Hitbox && t.id == hit; });
		const std::string line = file + " names the hit \"" + n + "\": no hitbox bar \"" + hit + "\" in this attack";
		if (!has && std::find(problems.begin(), problems.end(), line) == problems.end()) problems.push_back(line);
	}
	return problems;
}

void TimelineTab::Refresh(Entry& e)
{
	ReadSlowdownFile();
	e.text = TimelineFile::ToText(e.doc);
	e.problems = e.Editable() ? ProblemsOf(e) : e.diskProblems;
	PlaceSlowWindows();
}

void TimelineTab::Commit()
{
	Entry* e = Current();
	if (e == nullptr) return;
	const std::string text = TimelineFile::ToText(e->doc);
	const bool gesture = m_drag != Drag::None || ImGui::IsAnyItemActive();
	if (text != e->text) Refresh(*e);
	// one undo step per gesture (a whole drag, a typed number), taken when it ends
	if (!gesture && TimelineFile::ToText(e->committed) != text)
	{
		e->undo.push_back(e->committed);
		if (e->undo.size() > kUndoSteps) e->undo.erase(e->undo.begin());
		e->committed = e->doc;
	}
}

void TimelineTab::Select(const std::string& name)
{
	for (size_t i = 0; i < m_entries.size(); ++i)
		if (m_entries[i].name == name && m_selected != (int)i) { m_selected = (int)i; m_track = m_clip = -1; m_frame = 0; m_playing = false; }
}

TimelineTab::Entry* TimelineTab::Current()
{
	return m_selected >= 0 && m_selected < (int)m_entries.size() ? &m_entries[m_selected] : nullptr;
}

const TimelineTab::Entry* TimelineTab::Selected() const
{
	return m_selected >= 0 && m_selected < (int)m_entries.size() ? &m_entries[m_selected] : nullptr;
}

int TimelineTab::SlowWindowCount(const std::string& name) const
{
	int n = 0;
	for (const EnemyAttackSlowdown::Placed& p : m_slow.windows) n += p.attack->timeline == name ? 1 : 0;
	return n;
}

int TimelineTab::DirtyCount() const
{
	int n = DirtyIn(m_entries);
	for (const auto& [id, kept] : m_kept) n += DirtyIn(kept.entries);
	return n;
}

std::string TimelineTab::DirtyActors() const
{
	std::string names;
	auto add = [&](const std::string& id)
		{
			const int a = m_ws->Find(id);
			names += (names.empty() ? "" : ", ") + (a >= 0 ? m_ws->At(a).Name() : id);
		};
	if (DirtyIn(m_entries) > 0) add(m_actorId);
	for (const auto& [id, kept] : m_kept) if (DirtyIn(kept.entries) > 0) add(id);
	return names;
}

// ---- edits ------------------------------------------------------------------------------------------------------

void TimelineTab::SelectTrack(int index) { m_track = index; m_clip = -1; }
void TimelineTab::SelectClip(int index) { m_clip = index; m_track = -1; }

void TimelineTab::SetFrame(int frame)
{
	const Entry* e = Selected();
	m_frame = e != nullptr ? std::clamp(frame, 0, (std::max)(0, e->doc.length - 1)) : 0;
}

TimelineFile::Track* TimelineTab::SelectedTrack()
{
	Entry* e = Current();
	return e != nullptr && m_track >= 0 && m_track < (int)e->doc.tracks.size() ? &e->doc.tracks[m_track] : nullptr;
}

TimelineFile::Clip* TimelineTab::SelectedClip()
{
	Entry* e = Current();
	return e != nullptr && m_clip >= 0 && m_clip < (int)e->doc.clips.size() ? &e->doc.clips[m_clip] : nullptr;
}

void TimelineTab::BeginDrag(Drag mode, bool clip, int index, int frame)
{
	Entry* e = Current();
	if (e == nullptr || !e->Editable()) return;
	m_drag = mode;
	m_dragClip = clip;
	m_dragIndex = index;
	m_dragGrab = frame;
	m_laneFrames = LaneFrames(*e);
	if (mode == Drag::Scrub || index < 0) return;
	if (clip) SelectClip(index); else SelectTrack(index);
	if (clip) { const Clip& c = e->doc.clips[index]; m_dragStart0 = c.start; m_dragEnd0 = c.End(); m_dragIn0 = c.clipIn; }
	else { const Track& t = e->doc.tracks[index]; m_dragStart0 = t.start; m_dragEnd0 = t.end; }
}

// the playground's drag rules: a clip's left edge trims its first frame (its content stays where it is), its right
// edge its last; a track's edges set its start / end; the playhead follows what moved, so the preview shows it
void TimelineTab::DragTo(int f)
{
	Entry* e = Current();
	if (e == nullptr || m_drag == Drag::None) return;
	m_playing = false;
	const int length = (std::max)(1, e->doc.length);
	const int delta = f - m_dragGrab;
	if (m_drag == Drag::Scrub) { SetFrame(f); return; }
	if (m_dragClip && m_dragIndex >= 0 && m_dragIndex < (int)e->doc.clips.size())
	{
		Clip& c = e->doc.clips[m_dragIndex];
		const int source = (std::max)(1, m_offer.clipFrames(c.clip));
		if (m_drag == Drag::Move) { c.start = (std::max)(0, m_dragStart0 + delta); m_frame = c.start; }
		else if (m_drag == Drag::Start)
		{
			const int in = Within(m_dragIn0 + delta, (std::max)(0, m_dragIn0 - m_dragStart0), c.clipOut - 1);
			c.start = m_dragStart0 + (in - m_dragIn0);
			c.clipIn = in;
			m_frame = c.start;
		}
		else if (m_drag == Drag::End) { c.clipOut = Within(c.clipIn + (f - c.start), c.clipIn + 1, source); m_frame = c.End() - 1; }
	}
	else if (!m_dragClip && m_dragIndex >= 0 && m_dragIndex < (int)e->doc.tracks.size())
	{
		Track& t = e->doc.tracks[m_dragIndex];
		if (m_drag == Drag::Move)
		{
			const int span = m_dragEnd0 - m_dragStart0;
			t.start = std::clamp(m_dragStart0 + delta, 0, (std::max)(0, length - span));
			t.end = t.start + span;
			m_frame = t.start;
		}
		else if (m_drag == Drag::Start) { t.start = Within(f, 0, t.end - 1); m_frame = t.start; }
		else if (m_drag == Drag::End) { SetBarEnd(f); m_frame = t.end - 1; } // the LAST frame it is on
	}
	SetFrame(m_frame);
}

void TimelineTab::EndDrag() { m_drag = Drag::None; m_dragIndex = -1; }

void TimelineTab::SetBarEnd(int frame)
{
	Entry* e = Current();
	Track* t = SelectedTrack();
	if (e == nullptr || t == nullptr) return;
	t->end = Within(frame, t->start + 1, (std::max)(1, e->doc.length));
}

void TimelineTab::SetLength(int frames)
{
	if (Entry* e = Current()) e->doc.length = std::clamp(frames, 1, kMaxFrames);
}

void TimelineTab::AddTrack(Kind kind)
{
	Entry* e = Current();
	if (e == nullptr || !e->Editable()) return;
	Track t;
	t.kind = kind;
	const int length = (std::max)(1, e->doc.length);
	t.start = std::clamp(m_frame, 0, length - 1);
	t.end = (std::min)(t.start + kNewBarFrames, length);
	if (kind == Kind::Hitbox) { t.id = UniqueId(e->doc, "hit"); t.hitbox = m_offer.hitboxes.empty() ? std::string() : m_offer.hitboxes.front(); }
	else if (kind == Kind::Tracking)
	{
		t.id = UniqueId(e->doc, "track");
		// the motion and numbers of a tracking bar that already exists (this attack's first, else any attack's): a
		// starting point the game accepts, never numbers made up here; no bar anywhere: the registry's first motion
		std::vector<const Doc*> docs{ &e->doc };
		for (const Entry& o : m_entries) docs.push_back(&o.disk);
		const Track* from = nullptr;
		for (const Doc* d : docs)
			for (const Track& x : d->tracks)
				if (x.kind == Kind::Tracking && from == nullptr) from = &x;
		if (from != nullptr) { t.tracking = from->tracking; t.reach = from->reach; }
		else if (!m_offer.tracking.empty()) t.tracking = m_offer.tracking.front();
	}
	else if (kind == Kind::Param)
	{
		t.id = UniqueId(e->doc, "value");
		const std::vector<std::string> params = OfferFor(e->name).params;
		t.param = params.empty() ? std::string() : params.front(); // none: the check says no state plays this file
	}
	else { t.id = UniqueId(e->doc, "speed"); t.speed = 1.0f; }
	e->doc.tracks.push_back(t);
	SelectTrack((int)e->doc.tracks.size() - 1);
	m_status = "Added " + t.id + " at frame " + std::to_string(t.start);
}

void TimelineTab::DuplicateTrack(int index)
{
	Entry* e = Current();
	if (e == nullptr || !e->Editable() || index < 0 || index >= (int)e->doc.tracks.size()) return;
	Track copy = e->doc.tracks[index];
	copy.id = UniqueId(e->doc, (copy.id + "_").c_str());
	e->doc.tracks.insert(e->doc.tracks.begin() + index + 1, copy);
	SelectTrack(index + 1); // the copy: it is the one the next edit is meant for
	m_status = "Duplicated as " + copy.id;
}

void TimelineTab::DeleteTrack(int index)
{
	Entry* e = Current();
	if (e == nullptr || !e->Editable() || index < 0 || index >= (int)e->doc.tracks.size()) return;
	m_status = "Deleted " + e->doc.tracks[index].id;
	e->doc.tracks.erase(e->doc.tracks.begin() + index);
	m_track = -1;
}

void TimelineTab::AddClip(const std::string& clip)
{
	Entry* e = Current();
	const int frames = m_offer.clipFrames(clip);
	if (e == nullptr || !e->Editable() || frames <= 0) return;
	Clip c{ clip, ClipsEnd(e->doc), 0, frames }; // right after the last clip
	e->doc.clips.push_back(c);
	SelectClip((int)e->doc.clips.size() - 1);
	m_status = "Added " + clip + " (" + std::to_string(frames) + " frames) at frame " + std::to_string(c.start);
}

void TimelineTab::DeleteClip(int index)
{
	Entry* e = Current();
	if (e == nullptr || !e->Editable() || index < 0 || index >= (int)e->doc.clips.size()) return;
	m_status = "Deleted clip " + std::to_string(index + 1) + " (" + e->doc.clips[index].clip + ")";
	e->doc.clips.erase(e->doc.clips.begin() + index);
	m_clip = -1;
}

void TimelineTab::DeleteSelected()
{
	if (SelectedTrack() != nullptr) DeleteTrack(m_track);
	else if (SelectedClip() != nullptr) DeleteClip(m_clip);
}

void TimelineTab::Undo()
{
	Entry* e = Current();
	// mid-drag the next mouse move would write the dragged bar over the undone doc: undo once the drag is over
	if (e == nullptr || e->undo.empty() || m_drag != Drag::None) return;
	const std::string selected = SelectedTrack() != nullptr ? SelectedTrack()->id : "";
	e->doc = e->undo.back();
	e->undo.pop_back();
	e->committed = e->doc;
	// the same bar stays selected (by its id), not whatever bar now sits at its old place in the list
	m_track = -1;
	for (int i = 0; i < (int)e->doc.tracks.size(); ++i) if (!selected.empty() && e->doc.tracks[i].id == selected) m_track = i;
	m_clip = m_clip < (int)e->doc.clips.size() ? m_clip : -1;
	Refresh(*e);
	m_status = "Undone";
}

void TimelineTab::Revert()
{
	Entry* e = Current();
	if (e == nullptr || !e->Dirty()) return;
	e->undo.push_back(e->doc); // a revert can be undone
	e->doc = e->disk;
	e->committed = e->doc;
	m_track = m_clip = -1;
	Refresh(*e);
	m_status = "Back to the file on disk";
}

bool TimelineTab::Save()
{
	Entry* e = Current();
	if (e == nullptr) return false;
	Refresh(*e);
	if (!e->problems.empty())
	{
		m_status = "Not saved: the game would refuse it (" + std::to_string(e->problems.size()) + " problem" + (e->problems.size() == 1 ? "" : "s") + ", listed above the lanes)";
		std::wstring msg = L"TIMELINE TAB SAVE REFUSED " + Debug::ToWideString(e->path.c_str()) + L" (" + std::to_wstring(e->problems.size()) + L" problems, nothing written):\n";
		for (const std::string& p : e->problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	// written whole to <file>.tmp, then put in the file's place in one step: the game's save-time check never reads a
	// half-written file, and a failed write leaves the old file as it was. The game watches only the .timeline names.
	const std::string tmp = e->path + ".tmp";
	std::error_code dirError;
	std::filesystem::create_directories(std::filesystem::path(e->path).parent_path(), dirError); // an actor's first timeline
	{
		std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
		out << e->text;
		out.flush();
		if (!out) { out.close(); DeleteFileA(tmp.c_str()); m_status = "Could not write " + tmp + ": nothing changed"; return false; }
	}
	if (!MoveFileExW(Debug::ToWideString(tmp.c_str()).c_str(), Debug::ToWideString(e->path.c_str()).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DeleteFileA(tmp.c_str());
		// the game may be reading the file this instant: the old file is untouched, a second Save goes through
		m_status = "Could not replace " + e->path + " (in use?): nothing changed, press Save again";
		return false;
	}
	e->disk = e->doc;
	e->diskProblems.clear();
	e->diskText = e->text;
	m_status = "Saved " + e->path + ": the game uses it from this timeline's next start";
	// its hit lines in enemy_attacks.json follow its bars (deleted ones go, new ones get a line): written the same way
	const std::string slowdown = SyncedSlowdownText({ { e->name, &e->doc } });
	if (slowdown != m_slowdownText)
	{
		const std::string path = EnemyAttackSlowdown::kPath, slowTmp = path + ".tmp";
		bool written = false;
		{
			std::ofstream out(slowTmp, std::ios::binary | std::ios::trunc);
			out << slowdown;
			out.flush();
			written = (bool)out;
		}
		if (written && MoveFileExW(Debug::ToWideString(slowTmp.c_str()).c_str(), Debug::ToWideString(path.c_str()).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			m_slowdownText = slowdown;
			std::error_code stampError;
			m_slowdownStamp = std::filesystem::last_write_time(path, stampError);
			m_status += "; its hit lines in " + path + " updated";
		}
		else
		{
			DeleteFileA(slowTmp.c_str());
			m_status = "Saved " + e->path + ", but " + path + " could not be updated (in use?): press Save again";
		}
	}
	Debug::Log(Debug::ToWideString(("Timeline tab: saved " + e->path + " (written to " + tmp + ", then put in its place)\n").c_str()));
	return true;
}

// ---- playback ---------------------------------------------------------------------------------------------------

float TimelineTab::SpeedAt(const Entry& e, int frame) const
{
	if (!m_honourSpeed) return 1.0f;
	float speed = 1.0f;
	for (const Track& t : e.doc.tracks)
		if (t.kind == Kind::PlaySpeed && frame >= t.start && frame < t.end) speed = t.speed;
	for (const EnemyAttackSlowdown::Placed& p : m_slow.windows)
		if (p.attack->timeline == e.name && frame >= p.window.start && frame < p.window.end) speed = p.window.speed;
	return speed;
}

void TimelineTab::Tick(float seconds)
{
	FollowSelection();
	const Entry* e = Selected();
	if (e == nullptr || !m_playing || e->doc.length <= 0) return;
	// the timeline's own clock: 60 timeline frames a second at speed 1, as the game plays it with no slow motion
	m_frameAccum += seconds * 60.0f * SpeedAt(*e, m_frame);
	while (m_frameAccum >= 1.0f)
	{
		m_frameAccum -= 1.0f;
		m_frame = (m_frame + 1) % e->doc.length;
	}
}

int TimelineTab::LaneFrames(const Entry& e) const
{
	const int length = (std::max)(1, e.doc.length);
	return (std::max)(length, ClipsEnd(e.doc)) + (int)std::ceil(length * kRulerRoom);
}

void TimelineTab::HandleKeys()
{
	const ImGuiIO& io = ImGui::GetIO();
	if (io.WantTextInput) return; // typing a number: the keys belong to the field
	Entry* e = Current();
	if (e == nullptr) return;
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) Save();
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) Undo();
	if (io.KeyCtrl) return;
	const int length = (std::max)(1, e->doc.length);
	if (ImGui::IsKeyPressed(ImGuiKey_Space)) m_playing = !m_playing;
	if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) { m_playing = false; m_frame = (m_frame + 1) % length; }
	if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) { m_playing = false; m_frame = (m_frame - 1 + length) % length; }
	if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) DeleteSelected();
	if (Track* t = SelectedTrack(); t != nullptr && e->Editable())
	{
		if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) t->start = (std::min)(m_frame, t->end - 1);       // [ : starts here
		if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) t->end = (std::max)(m_frame + 1, t->start + 1); // ] : its last frame is here
	}
}

// ---- drawing ----------------------------------------------------------------------------------------------------

void TimelineTab::Draw(ImVec2 origin, ImVec2 size)
{
	FollowSelection();
	HandleKeys();
	const float middleWidth = size.x - kListWidth - kSideWidth - 2 * kPanelGap;
	EditorStyle::Hairlines(origin, ImVec2(origin.x + size.x - kSideWidth, origin.y + size.y)); // not under the preview: it would cover the model

	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kPanel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
	if (BeginPanel("##timeline_list", origin, ImVec2(kListWidth, size.y), true)) DrawList(ImGui::GetContentRegionAvail());
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	Entry* e = Current();
	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kBackground);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 16));
	if (BeginPanel("##timeline_body", ImVec2(origin.x + kListWidth + kPanelGap, origin.y), ImVec2(middleWidth, size.y), true))
	{
		if (e != nullptr) DrawBody(*e, ImGui::GetContentRegionAvail());
		else EditorStyle::Hint(NoTimelinesHint().c_str());
	}
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	const ImVec2 sidePos(origin.x + size.x - kSideWidth, origin.y);
	if (BeginPanel("##timeline_preview", sidePos, ImVec2(kSideWidth, kPreviewHeight), false))
	{
		DrawPreview(e, sidePos, ImVec2(kSideWidth, kPreviewHeight));
	}
	ImGui::End();

	ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorStyle::kPanel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
	if (BeginPanel("##timeline_inspector", ImVec2(sidePos.x, sidePos.y + kPreviewHeight + kPanelGap), ImVec2(kSideWidth, size.y - kPreviewHeight - kPanelGap), true))
	{
		if (e != nullptr) DrawInspector(*e);
	}
	ImGui::End();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	Commit();
}

std::string TimelineTab::NoTimelinesHint() const
{
	if (m_actorId.empty() && m_ws->Count() > 0) return "Please select an actor (the box above, or the Actor Editor's list).";
	if (m_actorId.empty()) return "No actors yet. Add one in the Actor Editor first.";
	return "No timelines yet: nothing in " + ActorTimelines::FolderOf(m_actorId) + ". Moves still built in code show up here once they are "
		+ ActorTimelines::kExtension + " files.";
}

void TimelineTab::DrawList(ImVec2 size)
{
	// the editor's one selected actor: picking another here picks it in every tab
	EditorStyle::SectionTitle("Actor");
	if (std::string chosen; ActorPicker("##actor", *m_ws, -1, chosen)) SelectActor(chosen);
	ImGui::Dummy(ImVec2(0, 8));
	EditorStyle::SectionTitle("Timelines");
	ImGui::Dummy(ImVec2(0, 4));
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		const Entry& e = m_entries[i];
		ImGui::PushID((int)i);
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float rowH = ImGui::GetTextLineHeight() * 2.0f + 12.0f;
		if (ImGui::Selectable("##entry", m_selected == (int)i, ImGuiSelectableFlags_AllowOverlap, ImVec2(0, rowH))) Select(e.name);
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const bool readable = e.Editable();
		const std::string title = (readable ? e.doc.displayName : e.name) + (e.Dirty() ? "  *" : "");
		dl->AddText(ImVec2(p.x + 8, p.y + 5), ImGui::GetColorU32(EditorStyle::kText), title.c_str());
		const int slow = SlowWindowCount(e.name);
		std::string sub;
		ImVec4 colour = EditorStyle::kTextMuted;
		if (!readable) { sub = "refused (" + std::to_string(e.diskProblems.size()) + " problems)"; colour = EditorStyle::kBad; }
		else if (e.Dirty()) { sub = "unsaved changes" + (e.problems.empty() ? std::string() : ", " + std::to_string(e.problems.size()) + " problems"); colour = e.problems.empty() ? EditorStyle::kWarn : EditorStyle::kBad; }
		else sub = e.name + ActorTimelines::kExtension + ", " + std::to_string(e.doc.length) + " f" + (slow > 0 ? ", " + std::to_string(slow) + " slow" : "");
		dl->AddText(ImVec2(p.x + 8, p.y + 7 + ImGui::GetTextLineHeight()), ImGui::GetColorU32(colour), sub.c_str());
		ImGui::PopID();
	}
	ImGui::Dummy(ImVec2(0, 8));
	DrawNewTimeline();
	ImGui::SameLine();
	if (EditorStyle::QuietButton("Reload files")) Reload();
	ImGui::Dummy(ImVec2(0, 4));
	EditorStyle::Hint("Reload reads every file again; an attack with unsaved changes keeps them.");
	ImGui::Dummy(ImVec2(0, 10));
	EditorStyle::SectionTitle("Keys");
	ImGui::Dummy(ImVec2(0, 2));
	EditorStyle::Hint("Space  play / pause\nLeft / Right  one frame\n[ / ]  the selected bar starts / ends here\nCtrl+S  save    Ctrl+Z  undo\n"
		"Drag a bar's middle to move it, an edge to set its start or end. Drag the ruler to scrub.\n"
		"Preview: drag to orbit, wheel to zoom, double-click to frame.");
}

void TimelineTab::DrawProblems(const Entry& e)
{
	if (e.problems.empty()) return;
	const bool refusedOnDisk = !e.Editable();
	ImGui::PushStyleColor(ImGuiCol_ChildBg, refusedOnDisk ? EditorStyle::kRefusedCard : EditorStyle::kProblemCard);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
	ImGui::BeginChild("##problems", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	if (refusedOnDisk) ImGui::TextColored(EditorStyle::kBad, "This timeline file is refused (%d problem%s)", (int)e.problems.size(), e.problems.size() == 1 ? "" : "s");
	else ImGui::TextColored(EditorStyle::kBad, "Save would be refused (%d problem%s)", (int)e.problems.size(), e.problems.size() == 1 ? "" : "s");
	ImGui::PopFont();
	EditorStyle::Hint(refusedOnDisk ? "The game refuses it too and skips this attack. Fix the file in a text editor, then press Reload files."
		: "The game would refuse the file as it is now. Fix these, then save.");
	for (const std::string& p : e.problems) ImGui::BulletText("%s", p.c_str());
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
	ImGui::Dummy(ImVec2(0, 4));
}

void TimelineTab::DrawBody(Entry& e, ImVec2 size)
{
	// title row: the attack, its unsaved marker, the file actions on the right
	ImGui::PushFont(EditorStyle::GetFonts().title);
	ImGui::TextUnformatted(e.Editable() ? e.doc.displayName.c_str() : e.name.c_str());
	ImGui::PopFont();
	if (e.Dirty()) { ImGui::SameLine(0, 12); EditorStyle::Chip("unsaved", EditorStyle::kWarn); }
	const float buttons = 4 * 86.0f + 3 * ImGui::GetStyle().ItemSpacing.x;
	ImGui::SameLine(size.x - buttons);
	// the selected bar or clip (the Delete key does the same); up here so it is found without scrolling the inspector
	ImGui::BeginDisabled(!e.Editable() || (SelectedTrack() == nullptr && SelectedClip() == nullptr));
	if (ImGui::Button("Delete", ImVec2(86, 0))) DeleteSelected();
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(e.undo.empty());
	if (ImGui::Button("Undo", ImVec2(86, 0))) Undo();
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(!e.Dirty());
	if (ImGui::Button("Revert", ImVec2(86, 0))) Revert();
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(!e.Editable());
	if (EditorStyle::AccentButton("Save", ImVec2(86, 0))) Save();
	ImGui::EndDisabled();

	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("%s    %d frames (60 Hz timeline frames)    %s", e.path.c_str(), e.doc.length, e.doc.loop ? "loops" : "plays once");
	ImGui::PopStyleColor();
	ImGui::Dummy(ImVec2(0, 4));

	DrawProblems(e);
	if (!e.Editable()) return;
	if (!m_slow.problems.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, EditorStyle::kWarningCard);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
		ImGui::BeginChild("##slow_refused", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		ImGui::TextColored(EditorStyle::kWarn, "%s is refused for these timelines, so no attack would get a slow wind-up:", EnemyAttackSlowdown::kPath);
		for (const std::string& p : m_slow.problems) ImGui::BulletText("%s", p.c_str());
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		ImGui::Dummy(ImVec2(0, 4));
	}

	DrawTransport(e);
	EditorStyle::BeginCard("##lanes");
	DrawLanes(e);
	EditorStyle::EndCard();
}

void TimelineTab::DrawTransport(Entry& e)
{
	const int length = (std::max)(1, e.doc.length);
	if (EditorStyle::AccentButton(m_playing ? "Pause" : "Play", ImVec2(86, 0))) m_playing = !m_playing;
	ImGui::SameLine();
	if (ImGui::Button("|<", ImVec2(36, 0))) { m_playing = false; m_frame = 0; }
	ImGui::SameLine();
	ImGui::SetNextItemWidth(220);
	int frame = m_frame;
	if (ImGui::SliderInt("##frame", &frame, 0, length - 1, "frame %d")) { m_playing = false; SetFrame(frame); }
	ImGui::SameLine();
	ImGui::Checkbox("Play-speed windows change the preview", &m_honourSpeed);
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("x%.2f here", SpeedAt(e, m_frame));
	ImGui::PopStyleColor();
}

void TimelineTab::DrawLanes(Entry& e)
{
	const Doc& d = e.doc;
	const int length = (std::max)(d.length, 1);
	if (m_drag == Drag::None) m_laneFrames = LaneFrames(e);

	// the rows: a heading, the clips (file order), a heading, the tracks (file order), the windows added at load
	struct Row { bool section = false; std::string label, sub; bool clip = false; int index = -1; };
	std::vector<Row> rows;
	rows.push_back({ true, "Animation", "clips in a row" });
	for (int i = 0; i < (int)d.clips.size(); ++i) rows.push_back({ false, "clip " + std::to_string(i + 1), d.clips[i].clip, true, i });
	rows.push_back({ true, "Tracks", "in the file" });
	for (int i = 0; i < (int)d.tracks.size(); ++i)
	{
		const Track& t = d.tracks[i];
		std::string sub = t.kind == Kind::Hitbox ? t.hitbox + (t.swipe ? ", swipe" : "")
			: t.kind == Kind::Tracking ? t.tracking + ", " + Metres(t.reach.reach)
			: t.kind == Kind::Param ? t.param + " on" : "play speed " + Speed(t.speed);
		rows.push_back({ false, t.id, sub, false, i });
	}
	if (m_slow.covers) // only the actor whose timelines enemy_attacks.json covers gets slow wind-ups
	{
		rows.push_back({ true, "Added when the game loads", "" });
		rows.push_back({ false, "slow wind-ups", "enemy_attacks.json", false, -1 });
	}

	ImDrawList* dl = ImGui::GetWindowDrawList();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;
	const float x0 = origin.x + kLabelWidth;
	const float laneW = (std::max)(width - kLabelWidth - 6.0f, 60.0f);
	const float ppf = laneW / (float)(std::max)(1, m_laneFrames);
	auto X = [&](float frame) { return x0 + frame * ppf; };
	auto FrameAt = [&](float x) { return (int)std::lround((x - x0) / ppf); };
	float height = kRulerHeight;
	for (const Row& r : rows) height += r.section ? kSectionHeight : kLaneHeight;
	const float lineH = ImGui::GetTextLineHeight();
	ImFont* heading = EditorStyle::GetFonts().heading != nullptr ? EditorStyle::GetFonts().heading : ImGui::GetFont();

	// the canvas takes the mouse (one item for the whole lane area)
	ImGui::InvisibleButton("##lane_canvas", ImVec2(width, (std::max)(height, 1.0f)));
	const bool hovered = ImGui::IsItemHovered();
	const ImVec2 mouse = ImGui::GetIO().MousePos;

	// past the timeline's length: darker, so a clip dragged out there reads as outside
	dl->AddRectFilled(ImVec2(X((float)length), origin.y), ImVec2(x0 + laneW, origin.y + height), ImGui::GetColorU32(EditorStyle::kRowAlt));
	const int step = RulerStep(ppf);
	const int minor = step >= 5 && step / 5 * ppf >= 6.0f ? step / 5 : step;
	const ImU32 lineCol = ImGui::GetColorU32(EditorStyle::kLine);
	const ImU32 textMuted = ImGui::GetColorU32(EditorStyle::kTextMuted);
	for (int f = 0; f <= m_laneFrames; f += minor)
	{
		const bool major = f % step == 0;
		dl->AddLine(ImVec2(X((float)f), origin.y + kRulerHeight - (major ? 9.0f : 5.0f)), ImVec2(X((float)f), origin.y + kRulerHeight), lineCol);
		if (!major) continue;
		const std::string n = std::to_string(f);
		dl->AddText(ImVec2(X((float)f) - ImGui::CalcTextSize(n.c_str()).x * 0.5f, origin.y + 2), textMuted, n.c_str());
		dl->AddLine(ImVec2(X((float)f), origin.y + kRulerHeight), ImVec2(X((float)f), origin.y + height), ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kLine, 0.45f)));
	}
	dl->AddLine(ImVec2(x0, origin.y + kRulerHeight), ImVec2(x0 + laneW, origin.y + kRulerHeight), lineCol);
	dl->AddLine(ImVec2(X((float)length), origin.y), ImVec2(X((float)length), origin.y + height), ImGui::GetColorU32(EditorStyle::kTextMuted), 1.5f);
	dl->AddText(ImVec2(origin.x, origin.y + 2), textMuted, "frame");

	auto barText = [&](ImVec2 a, ImVec2 c, float from, const std::string& text, float y, float h)
	{
		if (text.empty() || c.x - from <= kMinTextWidth) return;
		dl->PushClipRect(ImVec2(from, a.y), ImVec2(c.x - 4, c.y), true);
		dl->AddText(ImVec2(from + 6, y + (h - lineH) * 0.5f), ImGui::GetColorU32(EditorStyle::kOnFill), text.c_str());
		dl->PopClipRect();
	};

	// rows, and what the mouse is over
	std::string tip;
	int hoverIndex = -1;
	bool hoverClip = false;
	Drag hoverMode = Drag::None;
	float y = origin.y + kRulerHeight;
	for (size_t i = 0; i < rows.size(); ++i)
	{
		const Row& r = rows[i];
		const float h = r.section ? kSectionHeight : kLaneHeight;
		if (r.section)
		{
			dl->AddText(heading, EditorStyle::kHeadingSize, ImVec2(origin.x, y + h - lineH - 4), ImGui::GetColorU32(EditorStyle::kText), r.label.c_str());
			if (!r.sub.empty())
			{
				const float w = heading->CalcTextSizeA(EditorStyle::kHeadingSize, FLT_MAX, 0.0f, r.label.c_str()).x;
				dl->AddText(ImVec2(origin.x + w + 10, y + h - lineH - 3), textMuted, r.sub.c_str());
			}
			y += h;
			continue;
		}
		const bool selected = r.index >= 0 && (r.clip ? r.index == m_clip : r.index == m_track);
		dl->AddRectFilled(ImVec2(origin.x, y), ImVec2(x0 + laneW, y + h), ImGui::GetColorU32(selected ? EditorStyle::kAccentDim : (i % 2 == 0 ? EditorStyle::kRowAlt : ImVec4(0, 0, 0, 0))));
		dl->AddText(ImVec2(origin.x + 12, y + (h - lineH) * 0.5f), ImGui::GetColorU32(EditorStyle::kText), r.label.c_str());
		if (!r.sub.empty())
		{
			const float w = ImGui::CalcTextSize(r.label.c_str()).x;
			dl->PushClipRect(ImVec2(origin.x, y), ImVec2(x0 - 6, y + h), true);
			dl->AddText(ImVec2(origin.x + 12 + w + 8, y + (h - lineH) * 0.5f), textMuted, r.sub.c_str());
			dl->PopClipRect();
		}
		const bool rowHovered = hovered && mouse.y >= y && mouse.y < y + h;

		int s = 0, en = 0;
		if (r.clip)
		{
			const Clip& c = d.clips[r.index];
			s = c.start; en = c.End();
			// the whole source clip, faint: what the trim cut off
			const int source = m_offer.clipFrames(c.clip);
			if (source > 0)
				dl->AddRectFilled(ImVec2((std::max)(x0, X((float)(c.start - c.clipIn))), y + kBarInset + 3), ImVec2((std::min)(x0 + laneW, X((float)(c.start - c.clipIn + source))), y + h - kBarInset - 3),
					ImGui::GetColorU32(EditorStyle::WithAlpha(kClipColour, kTrimAlpha)), kRounding);
			const ImVec2 a(X((float)s), y + kBarInset), b(X((float)en), y + h - kBarInset);
			dl->AddRectFilled(a, b, ImGui::GetColorU32(EditorStyle::WithAlpha(kClipColour, kBarAlpha)), kRounding);
			const int from = FadeFrom(d, (size_t)r.index);
			float solid = a.x;
			if (from >= 0)
			{
				const int fadeEnd = (std::min)(d.clips[from].End(), en);
				dl->AddRectFilled(a, ImVec2(X((float)fadeEnd), b.y), ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kPanelRaised, 1.0f - kFadeAlpha)), kRounding);
				solid = X((float)fadeEnd);
			}
			barText(a, b, solid, c.clip + "  clip " + std::to_string(c.clipIn) + "-" + std::to_string(c.clipOut), y, h);
			if (selected) dl->AddRect(a, b, ImGui::GetColorU32(EditorStyle::kText), kRounding, 0, 2.0f);
			if (rowHovered && mouse.x >= a.x && mouse.x <= b.x)
				tip = c.clip + "\n" + Frames(s, en) + " = clip frames " + std::to_string(c.clipIn) + "-" + std::to_string(c.clipOut) +
				(from >= 0 ? "\ncrossfades in from " + d.clips[from].clip : "");
		}
		else if (r.index >= 0)
		{
			const Track& t = d.tracks[r.index];
			s = t.start; en = t.end;
			const ImVec2 a(X((float)s), y + kBarInset), b(X((float)en), y + h - kBarInset);
			dl->AddRectFilled(a, b, ImGui::GetColorU32(EditorStyle::WithAlpha(ColourOf(t.kind), kBarAlpha)), kRounding);
			if (t.kind == Kind::Tracking) dl->AddLine(ImVec2(a.x, b.y - 1), ImVec2(b.x, a.y + 1), ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kOnFill, 0.5f)), 1.5f); // t ramps 0 -> 1
			const std::string text = t.kind == Kind::Hitbox ? "hit " + std::to_string(s) + "-" + std::to_string(en)
				: t.kind == Kind::Tracking ? Metres(t.reach.reach) + "  " + std::to_string(s) + "-" + std::to_string(en)
				: t.kind == Kind::Param ? t.param + " " + std::to_string(s) + "-" + std::to_string(en) : Speed(t.speed);
			barText(a, b, a.x, text, y, h);
			if (selected) dl->AddRect(a, b, ImGui::GetColorU32(EditorStyle::kText), kRounding, 0, 2.0f);
			if (rowHovered && mouse.x >= a.x && mouse.x <= b.x)
			{
				tip = t.kind == Kind::Hitbox ? "hitbox \"" + t.hitbox + "\" is on, " + Frames(s, en) + (t.swipe ? "\nthe swipe clip: no slow wind-up" : "")
					: t.kind == Kind::Tracking ? "moves toward the target (" + t.tracking + "), " + Frames(s, en) + "\nends " + Metres(t.reach.reach) + " from it"
					: t.kind == Kind::Param ? "the state value \"" + t.param + "\" is on, " + Frames(s, en) + "\noff before and after"
					: "plays " + Speed(t.speed) + ", " + Frames(s, en);
				if (!t.note.empty()) tip += "\n" + t.note;
			}
		}
		else
		{
			for (const EnemyAttackSlowdown::Placed& p : m_slow.windows)
			{
				if (p.attack->timeline != e.name) continue;
				const ImVec2 a(X((float)p.window.start), y + kBarInset), b(X((float)p.window.end), y + h - kBarInset);
				dl->AddRectFilled(a, b, ImGui::GetColorU32(EditorStyle::WithAlpha(kAddedColour, kBarAlpha)), kRounding);
				barText(a, b, a.x, Speed(p.window.speed), y, h);
				if (rowHovered && mouse.x >= a.x && mouse.x <= b.x)
					tip = "slow wind-up before hit \"" + p.hit + "\": " + Frames(p.window.start, p.window.end) + " at " + Speed(p.window.speed) + p.note +
					"\nplaced by the game from the hit's frames: move the hit and it moves along";
			}
		}
		// the mouse: an edge resizes, the middle moves, the empty lane scrubs (the slow wind-ups are the game's, not editable)
		if (rowHovered && mouse.x >= x0 - kEdgeGrab)
		{
			hoverMode = Drag::Scrub;
			if (r.index >= 0)
			{
				const float xs = X((float)s), xe = X((float)en), zone = (std::min)(kEdgeGrab, (xe - xs) / 3.0f);
				if (std::fabs(mouse.x - xe) <= zone) { hoverMode = Drag::End; hoverIndex = r.index; hoverClip = r.clip; }
				else if (std::fabs(mouse.x - xs) <= zone) { hoverMode = Drag::Start; hoverIndex = r.index; hoverClip = r.clip; }
				else if (mouse.x > xs && mouse.x < xe) { hoverMode = Drag::Move; hoverIndex = r.index; hoverClip = r.clip; }
			}
		}
		y += h;
	}
	if (hovered && mouse.y < origin.y + kRulerHeight && mouse.x >= x0) hoverMode = Drag::Scrub;

	// the playhead
	const float phx = X((float)m_frame + 0.5f);
	dl->AddLine(ImVec2(phx, origin.y), ImVec2(phx, origin.y + height), ImGui::GetColorU32(kPlayheadColour), 2.0f);
	dl->AddTriangleFilled(ImVec2(phx - 6, origin.y), ImVec2(phx + 6, origin.y), ImVec2(phx, origin.y + 9), ImGui::GetColorU32(kPlayheadColour));

	if (m_drag == Drag::None && (hoverMode == Drag::Start || hoverMode == Drag::End)) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoverMode != Drag::None)
	{
		const int f = std::clamp(FrameAt(mouse.x), 0, m_laneFrames);
		if (hoverMode == Drag::Scrub) { m_track = m_clip = -1; BeginDrag(Drag::Scrub, false, -1, f); DragTo(f); }
		else BeginDrag(hoverMode, hoverClip, hoverIndex, f);
	}
	if (m_drag != Drag::None)
	{
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) DragTo(std::clamp(FrameAt(mouse.x), 0, m_laneFrames));
		else EndDrag();
	}

	if (hovered && mouse.x >= x0)
	{
		const int f = std::clamp((int)((mouse.x - x0) / ppf), 0, m_laneFrames);
		dl->AddLine(ImVec2(X((float)f), origin.y), ImVec2(X((float)f), origin.y + height), ImGui::GetColorU32(EditorStyle::WithAlpha(EditorStyle::kAccent, kHoverLineAlpha)), 1.0f);
		if (m_drag == Drag::None) ImGui::SetTooltip("frame %d%s%s", f, tip.empty() ? "" : "\n", tip.c_str());
	}

	// the legend: a lane's colour is its kind
	ImGui::Dummy(ImVec2(0, 6));
	auto key = [](const char* text, const ImVec4& colour)
	{
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float h = ImGui::GetTextLineHeight();
		ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 3), ImVec2(p.x + 22, p.y + h - 3), ImGui::GetColorU32(EditorStyle::WithAlpha(colour, kBarAlpha)), kRounding);
		ImGui::Dummy(ImVec2(28, h));
		ImGui::SameLine(0, 0);
		ImGui::TextUnformatted(text);
		ImGui::SameLine(0, 22);
	};
	key("clip", kClipColour);
	key("hitbox on", ColourOf(Kind::Hitbox));
	key("tracking", ColourOf(Kind::Tracking));
	key("play speed", ColourOf(Kind::PlaySpeed));
	key("state value", ColourOf(Kind::Param));
	if (m_slow.covers) key("added at load", kAddedColour); // only the actor the slow wind-ups file covers has them
	ImGui::NewLine();
}

void TimelineTab::DrawPreview(const Entry* e, ImVec2 pos, ImVec2 size)
{
	// the selected actor's own model, materials and scale; a refused body (or no actor) shows nothing
	m_preview.SetModel(m_body.model, m_body.materials, m_body.scale);
	const Doc none;
	const Doc& doc = e != nullptr ? e->doc : none;
	std::vector<ModelPreview::TimelineClip> clips;
	for (const Clip& c : doc.clips)
		if (const char* file = ClipFileOf(m_body, c.clip)) clips.push_back({ file, c.start, c.clipIn, c.clipOut });
	// no timeline to play: it stands in its stand clip, as the Actor tab shows it
	if (e == nullptr)
		if (const char* file = ClipFileOf(m_body, m_body.standClip)) clips.push_back({ file, 0, 0, -1 });
	m_preview.ShowTimeline(clips, (float)m_frame);

	// the attack boxes on at this frame (the selected hitbox bar's box faint when it is off), the actor's own shapes
	std::vector<ModelPreview::ColliderShape> shapes;
	std::string on;
	for (const std::string& box : m_offer.hitboxes)
	{
		bool active = false, selected = false;
		for (int i = 0; i < (int)doc.tracks.size(); ++i)
		{
			const Track& t = doc.tracks[i];
			if (t.kind != Kind::Hitbox || t.hitbox != box) continue;
			active |= m_frame >= t.start && m_frame < t.end;
			selected |= i == m_track;
		}
		if (!active && !selected) continue;
		auto s = std::find_if(m_body.colliders.begin(), m_body.colliders.end(), [&](const ActorBody::ColliderDef& d) { return d.id == box; });
		if (s == m_body.colliders.end()) continue; // the game refuses that body: nothing to draw
		ModelPreview::ColliderShape c;
		c.bone = s->onLimb ? s->from : s->Between() ? s->betweenA : s->bone;
		c.joint = s->joint;
		c.onLimb = s->onLimb;
		c.reach = s->reach;
		c.back = s->back;
		c.bone2 = s->betweenB;
		c.capsule = !s->sphere;
		c.radius = s->radius;
		c.halfHeight = s->halfHeight;
		c.offset = s->offset;
		c.attack = true;
		c.enabled = active;
		shapes.push_back(c);
		if (active) on += std::string(on.empty() ? "" : ", ") + box;
	}
	m_preview.SetColliders(shapes);

	// tracking: the reach of the selected tracking bar, else of the one running at this frame
	const Track* reach = nullptr;
	if (const Track* t = SelectedTrack(); t != nullptr && t->kind == Kind::Tracking) reach = t;
	for (const Track& t : doc.tracks)
		if (reach == nullptr && t.kind == Kind::Tracking && m_frame >= t.start && m_frame < t.end) reach = &t;
	m_preview.SetReachMarker(reach != nullptr ? reach->reach.reach : 0.0f);

	const bool hovered = ImGui::IsWindowHovered();
	m_preview.Draw(pos.x, pos.y, size.x, size.y, hovered);

	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + 40), ImGui::GetColorU32(EditorStyle::kViewportBar));
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportText); // the overlay sits on the dark render, not on a panel
	ImGui::SetCursorScreenPos(ImVec2(pos.x + 14, pos.y + 9));
	ImGui::PushFont(EditorStyle::GetFonts().heading);
	ImGui::Text("Preview  frame %d", m_frame);
	ImGui::PopFont();
	ImGui::SetCursorScreenPos(ImVec2(pos.x + 14, pos.y + size.y - 2 * ImGui::GetTextLineHeightWithSpacing() - 8));
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kViewportTextMuted);
	ImGui::Text("hitbox on: %s", on.empty() ? "none" : on.c_str());
	if (reach != nullptr) ImGui::Text("ring: %s ends %s from the target", reach->id.c_str(), Metres(reach->reach.reach).c_str());
	else ImGui::TextUnformatted("ring: no tracking bar here");
	ImGui::PopStyleColor();
	if (!m_preview.Status().empty())
	{
		ImGui::SetCursorScreenPos(ImVec2(pos.x + 14, pos.y + size.y * 0.5f));
		ImGui::TextUnformatted(m_preview.Status().c_str());
	}
	ImGui::PopStyleColor();
}

void TimelineTab::DrawInspector(Entry& e)
{
	if (!e.Editable()) { EditorStyle::Hint("A refused file is shown read-only."); return; }
	if (Track* t = SelectedTrack()) DrawTrackInspector(e, *t);
	else if (Clip* c = SelectedClip()) DrawClipInspector(e, *c);
	else
	{
		EditorStyle::SectionTitle("Selected bar");
		EditorStyle::Hint("Click a bar in the lanes to edit its frames and numbers.");
	}

	ImGui::Dummy(ImVec2(0, 10));
	EditorStyle::SectionTitle("Add");
	if (EditorStyle::QuietButton("+ Hitbox")) AddTrack(Kind::Hitbox);
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Tracking")) AddTrack(Kind::Tracking);
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ Play speed")) AddTrack(Kind::PlaySpeed);
	ImGui::SameLine();
	if (EditorStyle::QuietButton("+ State value")) AddTrack(Kind::Param);
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo("##addclip", "+ Clip (after the last one)"))
	{
		for (const ActorBody::ClipDef& c : m_body.clips)
			if (ImGui::Selectable(c.id.c_str())) AddClip(c.id);
		ImGui::EndCombo();
	}
	// Save writes a listed attack's hit lines in enemy_attacks.json itself, so there is nothing more to tell
	EditorStyle::Hint("A new bar starts at the playhead.");

	ImGui::Dummy(ImVec2(0, 10));
	EditorStyle::SectionTitle("Timeline");
	ImGui::SetNextItemWidth(140);
	int length = e.doc.length;
	if (ImGui::InputInt("Length (frames)", &length)) SetLength(length);
	ImGui::SameLine();
	if (EditorStyle::QuietButton("= clips end") && ClipsEnd(e.doc) > 0) SetLength(ClipsEnd(e.doc));
}

void TimelineTab::DrawTrackInspector(Entry& e, Track& t)
{
	EditorStyle::SectionTitle(("Bar \"" + t.id + "\"").c_str());
	EditorStyle::Chip(KindLabel(t.kind), ColourOf(t.kind));
	ImGui::Dummy(ImVec2(0, 2));
	ImGui::SetNextItemWidth(130);
	if (ImGui::InputInt("Start", &t.start)) t.start = Within(t.start, 0, t.end - 1);
	ImGui::SameLine();
	if (ImGui::SmallButton("= playhead  [")) t.start = (std::min)(m_frame, t.end - 1);
	ImGui::SetNextItemWidth(130);
	if (int end = t.end; ImGui::InputInt("End", &end)) SetBarEnd(end);
	ImGui::SameLine();
	if (ImGui::SmallButton("= playhead + 1  ]")) t.end = (std::max)(m_frame + 1, t.start + 1);
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("On %s; the end frame is the first one off", Frames(t.start, t.end).c_str());
	ImGui::PopStyleColor();

	// the names come from the actor file (its attack colliders) and the motion registry, as the game binds them
	auto pick = [](const char* label, std::string& value, const std::vector<std::string>& names)
	{
		ImGui::SetNextItemWidth(200);
		if (!ImGui::BeginCombo(label, value.c_str())) return;
		for (const std::string& n : names)
			if (ImGui::Selectable(n.c_str(), value == n)) value = n;
		ImGui::EndCombo();
	};
	if (t.kind == Kind::Hitbox)
	{
		pick("Attack box", t.hitbox, m_offer.hitboxes);
		ImGui::Checkbox("The swipe (gets no slow wind-up)", &t.swipe);
	}
	else if (t.kind == Kind::Param)
	{
		const std::vector<std::string> params = OfferFor(e.name).params;
		pick("State value", t.param, params);
		EditorStyle::Hint(params.empty() ? "No state plays this file, so it has no state values to turn on."
			: "On in this window, off before and after it: what the state's rows read (its cancel window, its armor).");
	}
	else if (t.kind == Kind::Tracking)
	{
		pick("Motion", t.tracking, m_offer.tracking);
		const MotionDef* motion = MotionRegistry::Find(t.tracking);
		if (motion != nullptr) EditorStyle::Hint(motion->description.c_str());
		else EditorStyle::Hint(("\"" + t.tracking + "\" is not a registered motion: pick one above (Save refuses it).").c_str());
		// a number the motion does not read stays in the file as it is, greyed out here
		auto number = [&](MotionNumber n, const char* label, float* value, float step, float lo, float hi, const char* format, const char* hint)
		{
			const bool reads = motion != nullptr && motion->Reads(n);
			ImGui::BeginDisabled(!reads);
			ImGui::SetNextItemWidth(200);
			ImGui::DragFloat(label, value, step, lo, hi, format);
			ImGui::EndDisabled();
			EditorStyle::Hint(reads ? hint : "This motion does not use it.");
		};
		number(MotionNumber::Reach, "Reach (m)", &t.reach.reach, kReachDragStep, kReachMin, kReachMax, "%.2f",
			"Where the target stands when the window ends, centre to centre. The ring in the preview.");
		number(MotionNumber::WarpGain, "Warp gain", &t.reach.warpGain, kGainDragStep, kWarpGainMin, kWarpGainMax, "%.3f", "Share of the gap closed per frame.");
		number(MotionNumber::MaxStep, "Max step (m / frame)", &t.reach.maxStep, kStepDragStep, kMaxStepMin, kMaxStepMax, "%.3f",
			"The most it slides in one frame.");
	}
	else
	{
		ImGui::SetNextItemWidth(200);
		ImGui::DragFloat("Speed (x)", &t.speed, kSpeedDragStep, kSpeedMin, kSpeedMax, "%.2f");
	}
	ImGui::SetNextItemWidth(-1);
	InputString("##note", "note (free text)", t.note);

	ImGui::Dummy(ImVec2(0, 4));
	const int index = m_track;
	if (EditorStyle::QuietButton("Duplicate")) { DuplicateTrack(index); return; }
	ImGui::SameLine();
	if (EditorStyle::QuietButton("Delete bar")) { DeleteTrack(index); return; }
}

void TimelineTab::DrawClipInspector(Entry& e, Clip& c)
{
	EditorStyle::SectionTitle(("Clip " + std::to_string(m_clip + 1)).c_str());
	ImGui::SetNextItemWidth(-1);
	if (ImGui::BeginCombo("##clipname", c.clip.c_str()))
	{
		for (const ActorBody::ClipDef& f : m_body.clips)
			if (ImGui::Selectable(f.id.c_str(), c.clip == f.id)) { c.clip = f.id; c.clipIn = 0; c.clipOut = (std::max)(1, m_offer.clipFrames(c.clip)); }
		ImGui::EndCombo();
	}
	const int source = (std::max)(1, m_offer.clipFrames(c.clip));
	ImGui::SetNextItemWidth(130);
	if (ImGui::InputInt("Start (timeline)", &c.start)) c.start = (std::max)(0, c.start);
	ImGui::SetNextItemWidth(130);
	if (ImGui::InputInt("Clip in", &c.clipIn)) c.clipIn = Within(c.clipIn, 0, c.clipOut - 1);
	ImGui::SetNextItemWidth(130);
	if (ImGui::InputInt("Clip out", &c.clipOut)) c.clipOut = Within(c.clipOut, c.clipIn + 1, source);
	ImGui::PushStyleColor(ImGuiCol_Text, EditorStyle::kTextMuted);
	ImGui::Text("Timeline %d-%d plays clip frames %d-%d (of %d)", c.start, c.End(), c.clipIn, c.clipOut, source);
	ImGui::PopStyleColor();

	// the clip before this one (by start)
	int prev = -1;
	for (size_t i = 0; i < e.doc.clips.size(); ++i)
		if ((int)i != m_clip && e.doc.clips[i].start < c.start && (prev < 0 || e.doc.clips[i].start > e.doc.clips[prev].start)) prev = (int)i;
	if (prev >= 0)
	{
		const Clip& p = e.doc.clips[prev];
		const int gap = c.start - p.End();
		if (gap > 0) ImGui::Text("After clip %d: a %d frame gap (it holds its last frame)", prev + 1, gap);
		else if (gap == 0) ImGui::Text("Right after clip %d (a cut, no blend)", prev + 1);
		else ImGui::Text("Crossfades in from clip %d over %d frames", prev + 1, -gap);
		if (EditorStyle::QuietButton("Cut after previous")) c.start = p.End();
		ImGui::SameLine();
		if (EditorStyle::QuietButton("Crossfade")) c.start = (std::max)(p.start + 1, p.End() - m_blendFrames);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(90);
		if (ImGui::InputInt("frames##blend", &m_blendFrames)) m_blendFrames = (std::max)(1, m_blendFrames);
	}
	else EditorStyle::Hint("The first clip.");
	ImGui::Dummy(ImVec2(0, 4));
	if (EditorStyle::QuietButton("Delete clip")) DeleteClip(m_clip);
}

bool TimelineTab::NewTimeline(const std::string& name, std::string& error)
{
	if (m_actorId.empty()) { error = "Pick an actor first."; return false; }
	// the file name: letters, digits and _ (other characters become _), the name as typed is its display name
	std::string id;
	for (char c : name) id += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '_';
	if (id.empty() || name.find_first_not_of(' ') == std::string::npos) { error = "Give it a name."; return false; }
	const std::string path = ActorTimelines::PathOf(m_actorId, id);
	if (std::any_of(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.name == id; }) || std::filesystem::exists(path))
	{
		error = "\"" + id + "\" is already a timeline of " + m_actorId + ".";
		return false;
	}
	TimelineFile::Doc doc;
	doc.displayName = name;
	// the actor's stand animation as its first clip (any clip when it names none): a timeline plays at least one
	std::string clip = m_body.standClip;
	if (clip.empty() && !m_body.clips.empty()) clip = m_body.clips.front().id;
	const int frames = clip.empty() ? 0 : m_offer.clipFrames(clip);
	if (frames > 0) doc.clips.push_back({ clip, 0, 0, frames });
	doc.length = frames > 0 ? frames : 60;
	Entry e;
	e.name = id;
	e.path = path;
	e.doc = doc;
	e.committed = doc;
	e.text = TimelineFile::ToText(doc); // diskText stays empty: a file never saved, so it shows as unsaved
	m_entries.push_back(e);
	Select(id);
	if (Entry* added = Current()) Refresh(*added);
	m_status = "New timeline \"" + id + "\": press Save (Ctrl+S) to write " + path;
	return true;
}

void TimelineTab::DrawNewTimeline()
{
	ImGui::BeginDisabled(m_actorId.empty());
	if (EditorStyle::QuietButton("+ New Timeline")) { m_newName[0] = '\0'; m_newError.clear(); ImGui::OpenPopup("New timeline"); }
	ImGui::EndDisabled();
	if (!ImGui::BeginPopupModal("New timeline", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
	ImGui::Text("A new timeline of %s", m_actorId.c_str());
	if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(320);
	const bool enter = ImGui::InputText("##name", m_newName, sizeof(m_newName), ImGuiInputTextFlags_EnterReturnsTrue);
	EditorStyle::Hint("Its file name is made from the name (letters, digits, _). It starts with the stand animation.");
	if (!m_newError.empty()) ImGui::TextColored(EditorStyle::kBad, "%s", m_newError.c_str());
	if (EditorStyle::AccentButton("Create", ImVec2(110, 0)) || enter)
	{
		if (NewTimeline(m_newName, m_newError)) ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(110, 0))) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

namespace
{
	// a small value on one line, the way enemy_attacks.json is written by hand: { "a": 1, "b": true }
	std::string OneLine(const nlohmann::ordered_json& v)
	{
		if (!v.is_object()) return v.dump();
		std::string s = "{";
		bool first = true;
		for (auto it = v.begin(); it != v.end(); ++it) { s += (first ? " " : ", ") + nlohmann::json(it.key()).dump() + ": " + OneLine(it.value()); first = false; }
		return s + (first ? "}" : " }");
	}
	// the file's own layout: top keys one per line, every attack a block, every hit one line
	std::string SlowdownToText(const nlohmann::ordered_json& j)
	{
		std::string s = "{\n";
		size_t i = 0;
		for (auto it = j.begin(); it != j.end(); ++it, ++i)
		{
			s += "  " + nlohmann::json(it.key()).dump() + ": ";
			if (it.key() == "attacks" && it->is_object())
			{
				s += "{\n";
				size_t a = 0;
				for (auto at = it->begin(); at != it->end(); ++at, ++a)
				{
					if (at->empty()) { s += "    " + nlohmann::json(at.key()).dump() + ": {}" + (a + 1 < it->size() ? ",\n" : "\n"); continue; }
					s += "    " + nlohmann::json(at.key()).dump() + ": {\n";
					size_t h = 0;
					for (auto hit = at->begin(); hit != at->end(); ++hit, ++h)
						s += "      " + nlohmann::json(hit.key()).dump() + ": " + OneLine(hit.value()) + (h + 1 < at->size() ? ",\n" : "\n");
					s += std::string("    }") + (a + 1 < it->size() ? ",\n" : "\n");
				}
				s += "  }";
			}
			else s += OneLine(it.value());
			s += i + 1 < j.size() ? ",\n" : "\n";
		}
		return s + "}\n";
	}
}

std::string TimelineTab::SyncedSlowdownText(const std::vector<std::pair<std::string, const Doc*>>& docs) const
{
	if (!m_slowdownReadable) return m_slowdownText;
	nlohmann::ordered_json j = nlohmann::ordered_json::parse(m_slowdownText, nullptr, false);
	// a file about another actor, or one the game refuses anyway: left exactly as it is (its own check reports it)
	if (j.is_discarded() || !j.is_object() || !j.contains("actor") || !j["actor"].is_string() || j["actor"].get<std::string>() != m_actorId ||
		!j.contains("attacks") || !j["attacks"].is_object())
		return m_slowdownText;
	nlohmann::ordered_json& attacks = j["attacks"];
	bool changed = false;
	for (const auto& [name, doc] : docs)
	{
		const std::vector<EnemyAttackSlowdown::Hit> hits = EnemyAttackSlowdown::HitsOf(*doc);
		nlohmann::ordered_json before = attacks.contains(name) ? attacks[name] : nlohmann::ordered_json::object();
		nlohmann::ordered_json after = nlohmann::ordered_json::object();
		for (const EnemyAttackSlowdown::Hit& hit : hits)
		{
			// a line it already had keeps its settings; the swipe flag always follows the bar (the game checks they match)
			nlohmann::ordered_json line = before.contains(hit.id) && before[hit.id].is_object() ? before[hit.id] : nlohmann::ordered_json::object();
			line["swipe"] = hit.swipe;
			after[hit.id] = line;
		}
		// only attacks the file already lists: the game takes its attacks from the actor file, and refuses a name here that
		// the actor doesn't attack with, so a timeline not listed yet is left for its own "is missing" problem to name
		if (!attacks.contains(name)) continue;
		if (after != before) { attacks[name] = after; changed = true; }
	}
	if (!changed) return m_slowdownText;
	// the file keeps its own line endings, so a diff shows only the lines that changed
	std::string text = SlowdownToText(j);
	if (m_slowdownText.find("\r\n") != std::string::npos)
	{
		std::string crlf;
		for (char c : text) { if (c == '\n') crlf += '\r'; crlf += c; }
		text = crlf;
	}
	return text;
}
