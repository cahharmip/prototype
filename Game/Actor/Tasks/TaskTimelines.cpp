#include "TaskTimelines.h"
#include "../Body/ActorBody.h"
#include "../../Timeline/ActorTimelines.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include <algorithm>

TaskTimelines::~TaskTimelines()
{
	for (Entry& e : m_entries) delete e.pending; // never handed to the playlist
}

void TaskTimelines::BindParams(const std::vector<ParamDecl>& schema, ParamTable& instance)
{
	std::vector<std::string> unused; // only declared bool ids are bound: a Bind of one cannot fail
	for (const ParamDecl& d : schema)
	{
		if (d.type != ParamType::Bool) continue;
		Param<bool>& p = m_params.emplace_back();
		p.Bind(schema, instance, d.id, unused);
		m_bindings.params.push_back({ d.id, [&p](bool on) { p.Set(on); } });
	}
}

int TaskTimelines::Add(ActorBody& body, const std::string& actorId, const std::string& name, const std::string& playlistName,
	const std::string& key, std::vector<std::string>& problems)
{
	if (m_body == nullptr) // the body's offer once; the params came from Configure
	{
		m_body = &body;
		m_actorId = actorId;
		const TimelineFile::Bindings offer = body.FileBindings();
		m_bindings.animator = offer.animator;
		m_bindings.hitboxes = offer.hitboxes;
		m_bindings.motions = offer.motions;
		m_bindings.vfx = offer.vfx;
	}
	const std::string where = "tuning \"" + key + "\": \"" + name + "\"";
	if (body.Playlist()->Has(playlistName))
	{
		problems.push_back(where + " is already played by another step of this state; give each step its own file");
		return -1;
	}
	Entry e;
	e.name = name;
	e.playlistName = playlistName;
	e.path = ActorTimelines::PathOf(actorId, name);
	std::error_code ec;
	e.stamp = std::filesystem::last_write_time(e.path, ec); // read before the file: a save while loading is seen at the next start
	std::vector<std::string> fileProblems;
	Timeline* timeline = TimelineFile::Build(e.path, m_bindings, e.doc, fileProblems);
	for (const std::string& p : fileProblems) problems.push_back(where + " (" + e.path + "): " + p);
	if (timeline == nullptr) return -1;
	body.Playlist()->AddTimeline(timeline, playlistName);
	m_entries.push_back(std::move(e));
	return (int)m_entries.size() - 1;
}

void TaskTimelines::ReadAgain(Entry& e)
{
	const std::wstring who = Debug::ToWideString((m_actorId + ": timeline \"" + e.name + "\"").c_str());
	std::vector<std::string> problems;
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Build(e.path, m_bindings, doc, problems);
	if (timeline == nullptr)
	{
		std::wstring msg = L"TIMELINE REFUSED " + Debug::ToWideString(e.path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems): " + who + L" keeps the one it had:\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return;
	}
	delete e.pending; // saved twice before its next start: the newer one wins
	e.pending = timeline;
	e.pendingDoc = doc;
	Debug::Log(who + L" reloaded from " + Debug::ToWideString(e.path.c_str()) + L"\n");
}

void TaskTimelines::Play(int index, bool restartIfAlreadyPlaying)
{
	Entry& e = m_entries[index];
	std::error_code ec;
	const auto stamp = std::filesystem::last_write_time(e.path, ec);
	if (!ec && stamp != e.stamp) // gone for a moment (an editor replacing it): looked at again at the next start
	{
		e.stamp = stamp;
		ReadAgain(e);
	}
	// the one playing now cannot be swapped under its own tracks: it waits for a start that follows another timeline
	if (e.pending != nullptr && !m_body->Playlist()->IsCurrent(e.playlistName))
	{
		Timeline* next = e.pending;
		e.pending = nullptr;
		if (m_body->Playlist()->Replace(e.playlistName, next))
		{
			e.doc = e.pendingDoc;
			Debug::Log(Debug::ToWideString((m_actorId + ": timeline \"" + e.name + "\" plays its reloaded file from this start\n").c_str()));
		}
	}
	m_body->Playlist()->Play(e.playlistName, restartIfAlreadyPlaying);
}

int TaskTimelines::FirstHitFrame(const TimelineFile::Doc& doc)
{
	int first = -1;
	for (const TimelineFile::Track& t : doc.tracks)
		if (t.kind == TimelineFile::Kind::Hitbox && (first < 0 || t.start < first)) first = t.start;
	return first;
}

int TaskTimelines::TicksTo(const TimelineFile::Doc& doc, int frame)
{
	// the timeline's own advance (Timeline::Update): each tick it moves by the speed of the window it is in, 1 outside
	float at = 0.0f;
	int ticks = 0;
	while (at < (float)frame)
	{
		float speed = 1.0f;
		for (const TimelineFile::Track& t : doc.tracks)
			if (t.kind == TimelineFile::Kind::PlaySpeed && (int)at >= t.start && (int)at < t.end) speed = t.speed;
		at += speed;
		++ticks;
	}
	return ticks;
}
