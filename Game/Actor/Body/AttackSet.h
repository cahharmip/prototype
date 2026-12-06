#pragma once
#include "../../Timeline/AttackHits.h"
#include "../../Timeline/EnemyAttackEvents.h"
#include "../../Timeline/EnemyAttackTest.h"
#include "../../Timeline/TimelineFile.h"
#include <filesystem>
#include <string>
#include <vector>

class TimelinePlaylist;

// An actor's attacks: every timeline file in its folder that its states do not play (ActorTimelines), sorted by name,
// each in its playlist under its name. A refused file is a one-frame stand-in, so a pick of it ends at once. The
// Director's beats are added to them from their hits (EnemyAttackEvents, AttackHits).
// While it runs (enemy_attack_test.json): the files are watched, and a saved one is loaded again and plays from that
// attack's next start (a refused one leaves the old one playing); its repeat key makes every pick the next attack.
class AttackSet
{
public:
	// the attacks in its folder: every timeline file but its states' own
	static std::vector<std::string> NamesOf(const std::string& actorId, const std::vector<std::string>& stateTimelines);

	// every attack into `playlist` with `bindings` (kept: a reloaded file binds to the same colliders and functions),
	// then the Director's beats, posted through `post`
	void Load(const std::string& actorId, const std::vector<std::string>& names, const TimelineFile::Bindings& bindings,
		TimelinePlaylist& playlist, const EnemyAttackEvents::Post& post);
	const std::vector<std::string>& Names() const { return m_names; }
	const std::vector<std::string>& Refused() const { return m_refused; }
	const EnemyAttackEvents::Names& BeatNames() const { return m_beatNames; }

	// an attack starts: a file saved since its last start plays from this start
	void UseReloaded(const std::string& name);
	// every tick: the files' save times, every fileCheckTicks ticks
	void Watch();
	// the repeat key's press: every pick is the next attack by name, after the last one its own picks again ("")
	std::string CycleRepeat();
	int RepeatKey() const { return m_test.repeatKey; } // -1 = none (the file was refused)

private:
	struct AttackFile
	{
		std::string path;
		std::filesystem::file_time_type stamp{}; // the save time it was read at
		TimelineFile::Doc doc;                   // what plays now
		Timeline* reloaded = nullptr;            // a newer file, waiting for this attack's next start
		TimelineFile::Doc reloadedDoc;
	};
	void Reload(size_t index);

	std::string m_actorId;
	std::vector<std::string> m_names;
	std::vector<std::string> m_refused;
	std::vector<AttackFile> m_files;
	std::vector<AttackHits::Attack> m_attacks; // the same order: the hits the Director's beats were placed from
	EnemyAttackEvents::Names m_beatNames;
	EnemyAttackEvents::Post m_post;
	TimelineFile::Bindings m_bindings;
	TimelinePlaylist* m_playlist = nullptr;
	EnemyAttackTest::Tuning m_test;
	int m_fileCheckTick = 0;
	int m_repeat = -1; // index into m_names, -1 = its own picks
};
