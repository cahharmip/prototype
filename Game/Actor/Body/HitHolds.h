#pragma once
#include <string>
#include <vector>

class BaseCollider;
class TimelinePlaylist;

class HitHolds
{
public:
	struct Tuning
	{
		int counterMaxFrames = 240;
		int furyFreezeFrames = 2;
	};

	void Read(const std::string& actorFile);

	void StartCounterHold(TimelinePlaylist& playlist);
	bool ReleaseCounterHold(TimelinePlaylist& playlist);
	void HoldForFury(TimelinePlaylist& playlist);
	void ReleaseFuryHold(TimelinePlaylist& playlist);
	bool IsFuryHeld() const { return m_furyHeld; }

	float BodyTime(float deltaTime, bool reacting) const { return m_furyHeld && !reacting ? 0.0f : deltaTime; }
	bool AfterUpdate(TimelinePlaylist& playlist, const std::vector<BaseCollider*>& attackBoxes, bool reacting);
	bool HitStopped(const TimelinePlaylist& playlist) const;

private:
	static constexpr int kCounterFreezeMargin = 10;

	Tuning m_tuning;
	bool m_counterHeld = false;
	bool m_furyHeld = false;
	int m_counterHeldFrames = 0;
};
