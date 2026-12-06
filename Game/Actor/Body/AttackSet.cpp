#include "AttackSet.h"
#include "../../Timeline/ActorTimelines.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/pch.h"
#include <algorithm>

namespace
{
	std::wstring Wide(const std::string& text) { return Debug::ToWideString(text.c_str()); }
	std::wstring Fixed2(float number) { wchar_t text[32]; swprintf_s(text, L"%.2f", number); return text; }
}

std::vector<std::string> AttackSet::NamesOf(const std::string& actorId, const std::vector<std::string>& stateTimelines)
{
	std::vector<std::string> names = ActorTimelines::NamesOf(actorId);
	std::erase_if(names, [&](const std::string& name) { return std::find(stateTimelines.begin(), stateTimelines.end(), name) != stateTimelines.end(); });
	return names;
}

void AttackSet::Load(const std::string& actorId, const std::vector<std::string>& names, const TimelineFile::Bindings& bindings,
	TimelinePlaylist& playlist, const EnemyAttackEvents::Post& post)
{
	m_actorId = actorId;
	m_names = names;
	m_bindings = bindings;
	m_playlist = &playlist;
	m_post = post;
	for (const std::string& name : m_names)
	{
		TimelineFile::Doc doc;
		AttackFile file;
		file.path = ActorTimelines::PathOf(m_actorId, name);
		std::error_code error;
		file.stamp = std::filesystem::last_write_time(file.path, error); // read before the file: a save while loading is seen next check
		Timeline* timeline = TimelineFile::Load(file.path, m_bindings, doc);
		const bool refused = timeline == nullptr;
		if (refused)
		{
			// a one-frame stand-in, so a pick of this attack ends its attacking state at once instead of waiting forever
			timeline = new Timeline(1);
			timeline->isLooping = false;
			Debug::Log(Wide(m_actorId) + L": the attack \"" + Wide(name) + L"\" is skipped (its timeline file was refused)\n");
		}
		playlist.AddTimeline(timeline, name);
		if (refused) m_refused.push_back(name);
		m_attacks.push_back({ name, timeline, refused ? std::vector<AttackHits::Hit>{} : AttackHits::HitsOf(doc), refused });
		if (!refused) file.doc = doc;
		m_files.push_back(file);
	}
	m_beatNames = EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, m_actorId, m_attacks, m_post);
	EnemyAttackTest::Load(EnemyAttackTest::kPath, m_test);
}

void AttackSet::UseReloaded(const std::string& name)
{
	for (size_t i = 0; i < m_files.size(); ++i)
	{
		AttackFile& file = m_files[i];
		if (name != m_names[i] || file.reloaded == nullptr) continue;
		if (!m_playlist->Replace(name, file.reloaded)) { file.reloaded = nullptr; return; } // deleted, logged by the playlist
		m_attacks[i].target = file.reloaded;
		m_attacks[i].hits = AttackHits::HitsOf(file.reloadedDoc);
		m_attacks[i].refused = false;
		file.doc = file.reloadedDoc;
		file.reloaded = nullptr;
		std::wstring reaches;
		for (const TimelineFile::Track& track : file.doc.tracks)
			if (track.type == TimelineFile::Type::Tracking)
				reaches += L" " + Wide(track.id) + L" reach " + Fixed2(track.reach.reach);
		Debug::Log(Wide(m_actorId) + L": \"" + Wide(name) + L"\" plays its reloaded file from this attack" +
			(reaches.empty() ? L"" : L" (tracking:" + reaches + L")") + L"\n");
		return;
	}
}

void AttackSet::Watch()
{
	if (m_test.fileCheckTicks <= 0 || ++m_fileCheckTick % m_test.fileCheckTicks != 0) return;
	for (size_t i = 0; i < m_files.size(); ++i)
	{
		std::error_code error;
		const auto stamp = std::filesystem::last_write_time(m_files[i].path, error);
		if (error || stamp == m_files[i].stamp) continue; // gone for a moment (an editor replacing it): next check
		m_files[i].stamp = stamp;
		Reload(i);
	}
}

// The same load as at start (the file's check against the names this body offers), then the Director's beats.
// A refused file: the attack keeps the timeline it plays now.
void AttackSet::Reload(size_t index)
{
	AttackFile& file = m_files[index];
	const std::string name = m_names[index];
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Load(file.path, m_bindings, doc);
	if (timeline == nullptr)
	{
		Debug::Log(Wide(m_actorId) + L": the changed \"" + Wide(name) + L"\" file is refused (problems above), the attack keeps the timeline it had\n");
		return;
	}
	std::vector<AttackHits::Attack> attacks = m_attacks;
	attacks[index] = { name, timeline, AttackHits::HitsOf(doc), false };
	EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, m_actorId, attacks, m_post, name);
	delete file.reloaded; // saved twice before its next start: the newer one wins
	file.reloaded = timeline;
	file.reloadedDoc = doc;
	Debug::Log(Wide(m_actorId) + L": \"" + Wide(name) + L"\" reloaded from " + Wide(file.path) + L", it plays from its next start\n");
}

std::string AttackSet::CycleRepeat()
{
	const int count = (int)m_names.size();
	m_repeat = m_repeat + 1 < count ? m_repeat + 1 : -1;
	if (m_repeat < 0)
	{
		Debug::Log(Wide(m_actorId) + L": repeat attack off (it picks its attacks again)\n");
		return std::string();
	}
	const std::string next = m_repeat + 1 < count ? m_names[m_repeat + 1] : std::string("off");
	Debug::Log(Wide(m_actorId) + L": repeat attack \"" + Wide(m_names[m_repeat]) + L"\": every attack is this one (" +
		Wide(m_test.repeatKeyName) + L" again: " + Wide(next) + L")\n");
	return m_names[m_repeat];
}
