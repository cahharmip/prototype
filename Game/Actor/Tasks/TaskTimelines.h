#pragma once
#include "../../Timeline/TimelineFile.h"
#include "../Runtime/ParamTable.h"
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

class ActorBody;
class Timeline;

// The .timeline files one Task plays on its actor's body (Game/Assets/Timelines/<actor id>/<name>.timeline, the
// actor's own folder): each is built with what the body offers a file (its attack colliders, the motions it can
// run, its animator) plus the on / off params of the Task's state, so a file's param track writes the state's own
// value (its cancel window, its armor) and the state's rows read it. Each goes into the body's playlist under its
// own name. A file saved while the game runs is read again at that timeline's next start (Play) and plays from
// that start; a refused one is logged with its problems and the timeline it replaced keeps playing.
class TaskTimelines
{
public:
	TaskTimelines() = default;
	~TaskTimelines();
	TaskTimelines(const TaskTimelines&) = delete; // the built tracks point into it
	TaskTimelines& operator=(const TaskTimelines&) = delete;

	// Configure: every bool param of the state's schema, so a file may write any of them
	void BindParams(const std::vector<ParamDecl>& schema, ParamTable& instance);

	// Bind: builds `name` into the body's playlist under `playlistName`. -1 = refused: one problem line per problem
	// of the file, prefixed with `key` (the tuning field that named it), so the actor is refused with them.
	int Add(ActorBody& body, const std::string& actorId, const std::string& name, const std::string& playlistName,
		const std::string& key, std::vector<std::string>& problems);

	// starts timeline `index` (a newer file on disk is read first, see the class comment)
	void Play(int index, bool restartIfAlreadyPlaying);
	const TimelineFile::Doc& Doc(int index) const { return m_entries[index].doc; }

	// the first frame any hitbox of the file is on; -1 = it has none
	static int FirstHitFrame(const TimelineFile::Doc& doc);
	// world ticks (time scale 1) the timeline takes from its start to `frame`, through its play-speed windows
	static int TicksTo(const TimelineFile::Doc& doc, int frame);

private:
	struct Entry
	{
		std::string name, path, playlistName;
		std::filesystem::file_time_type stamp{}; // the save time it was read at
		TimelineFile::Doc doc;                   // what plays now
		Timeline* pending = nullptr;             // a newer file, waiting for a start while the old one is not playing
		TimelineFile::Doc pendingDoc;
	};
	void ReadAgain(Entry& e);

	ActorBody* m_body = nullptr;
	std::string m_actorId;
	TimelineFile::Bindings m_bindings;
	std::deque<Param<bool>> m_params; // stable addresses: the built tracks write through them
	std::vector<Entry> m_entries;
};
