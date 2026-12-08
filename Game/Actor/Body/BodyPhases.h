#pragma once
#include <string>

class TimelinePlaylist;

class BodyPhases
{
public:
	void Read(const std::string& actorFile);

	int GetPhase() const { return m_phase; }
	int GetPhasesLeft() const { return m_count > m_phase ? m_count - m_phase : 0; }
	bool AtPhaseLine(bool isDead) const { return isDead && m_phase < m_count; }

	void EnterBreak(TimelinePlaylist& playlist, const std::string& timeline) const;
	void HoldBreakPose(TimelinePlaylist& playlist, const std::string& timeline) const;
	void PlayCutsceneClip(TimelinePlaylist& playlist, const std::string& timeline, bool letGo) const;
	void StartNext(TimelinePlaylist& playlist);

private:
	static constexpr int kHeldForever = 1 << 30;

	int m_phase = 1;
	int m_count = 1;
	float m_breakHoldFrame = 10.0f;
};
