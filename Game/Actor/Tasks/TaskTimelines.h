#pragma once
#include "../../Timeline/TimelineFile.h"
#include "../Runtime/ParamTable.h"
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

class ActorBody;
class Timeline;

class TaskTimelines
{
public:
	TaskTimelines() = default;
	~TaskTimelines();
	TaskTimelines(const TaskTimelines&) = delete;
	TaskTimelines& operator=(const TaskTimelines&) = delete;

	void BindParams(const std::vector<ParamDecl>& schema, ParamTable& instance);

	int Add(ActorBody& body, const std::string& actorId, const std::string& name, const std::string& playlistName,
		const std::string& key, std::vector<std::string>& problems);

	void Play(int index, bool restartIfAlreadyPlaying);
	const TimelineFile::Doc& Doc(int index) const { return m_entries[index].doc; }

	static int FirstHitFrame(const TimelineFile::Doc& doc);
	static int TicksTo(const TimelineFile::Doc& doc, int frame);

private:
	struct Entry
	{
		std::string name, path, playlistName;
		std::filesystem::file_time_type stamp{};
		TimelineFile::Doc doc;
		Timeline* pending = nullptr;
		TimelineFile::Doc pendingDoc;
	};
	void ReadAgain(Entry& e);

	ActorBody* m_body = nullptr;
	std::string m_actorId;
	TimelineFile::Bindings m_bindings;
	std::deque<Param<bool>> m_params;
	std::vector<Entry> m_entries;
};
