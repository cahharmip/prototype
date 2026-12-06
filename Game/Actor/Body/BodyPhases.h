#pragma once
#include <string>

class TimelinePlaylist;

// A body's phases, from the actor file's "phases": every phase but the last ends at a phase line, not in death. At
// its phase line it breaks: its clip plays up to breakHoldFrame and holds there until a cutscene lets go; the
// cutscene plays its clips on it and starts the next phase. No section: one phase, HP 0 is its death.
class BodyPhases
{
public:
	// its "phases" section (problems are logged with the file's name)
	void Read(const std::string& actorFile);

	int Phase() const { return m_phase; }
	int PhasesLeft() const { return m_count > m_phase ? m_count - m_phase : 0; }
	bool AtPhaseLine(bool isDead) const { return isDead && m_phase < m_count; }

	// its HP hit 0 before its last phase: the break clip from its start
	void EnterBreak(TimelinePlaylist& playlist, const std::string& timeline) const;
	// every tick of the break: once the clip reaches breakHoldFrame it holds there until a cutscene lets go
	void HoldBreakPose(TimelinePlaylist& playlist, const std::string& timeline) const;
	// a cutscene's clip on it, from its start; letGo = its break hold ends first
	void PlayCutsceneClip(TimelinePlaylist& playlist, const std::string& timeline, bool letGo) const;
	// after its HP was refilled: the next phase, its hold let go
	void StartNext(TimelinePlaylist& playlist);

private:
	static constexpr int kHeldForever = 1 << 30; // a freeze only a cutscene's letGo ends

	int m_phase = 1;
	int m_count = 1;
	float m_breakHoldFrame = 10.0f; // the break clip's frame it holds at
};
