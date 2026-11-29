#pragma once
#include "../Game/Timeline/EnemyAttackSlowdown.h"
#include "../Game/Timeline/TimelineFile.h"
#include "../Engine/Library/imgui/imgui.h"
#include <string>
#include <vector>

// The Timeline Editor tab, read-only for now: the enemy's attack timelines (Game/Assets/Timelines/Enemy/*.timeline)
// drawn as lanes on a frame ruler: the clips, every track of the file, and the slow wind-ups the game adds at load
// (placed by the game's own code from enemy_attacks.json, so the tab shows what the game will play). The files are
// read with the game's own reader, so a file the tab calls broken is one the game refuses too.
class TimelineTab
{
public:
	struct Entry
	{
		std::string name; // the attack's playlist name = the file name
		std::string path;
		TimelineFile::Doc doc;
		std::vector<std::string> problems; // the file's own; not empty = the game refuses it
	};

	void Init() { Reload(); }
	void Reload(); // every file again, from disk
	void Draw(ImVec2 origin, ImVec2 size);
	void Select(const std::string& name);

	const Entry* Selected() const;
	const EnemyAttackSlowdown::Plan& SlowWindows() const { return m_slow; }
	int SlowWindowCount(const std::string& name) const;

private:
	void DrawList(ImVec2 size);
	void DrawTimeline(const Entry& e, ImVec2 size);
	void DrawLanes(const Entry& e);

	std::vector<Entry> m_entries;
	int m_selected = 0;
	// Place keeps pointers into m_attacks: both are rebuilt together in Reload and never touched in between
	std::vector<EnemyAttackSlowdown::Attack> m_attacks;
	EnemyAttackSlowdown::Plan m_slow;
};
