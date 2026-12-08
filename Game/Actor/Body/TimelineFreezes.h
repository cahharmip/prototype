#pragma once
#include "../../../Engine/Component/Component.h"
#include <string>
#include <vector>

class BaseCollider;
class TimelinePlaylist;

class TimelineFreezes : public Component
{
public:
	struct Tuning
	{
		int counterMaxFrames = 240;
		int furyFreezeFrames = 2;
	};

	void Read(const std::string& actorFile);

	void StartCounterFreeze(TimelinePlaylist& playlist);
	bool EndCounterFreeze(TimelinePlaylist& playlist);
	void FreezeForFury(TimelinePlaylist& playlist);
	void EndFuryFreeze(TimelinePlaylist& playlist);
	bool IsFuryFrozen() const { return m_furyFrozen; }

	float BodyTime(float deltaTime, bool getsTimeUnderFury) const { return m_furyFrozen && !getsTimeUnderFury ? 0.0f : deltaTime; }
	bool AfterUpdate(TimelinePlaylist& playlist, const std::vector<BaseCollider*>& attackBoxes, bool getsTimeUnderFury);
	bool HitStopped(const TimelinePlaylist& playlist) const;

private:
	static constexpr int kCounterFreezeMargin = 10;

	Tuning m_tuning;
	bool m_counterFrozen = false;
	bool m_furyFrozen = false;
	int m_counterFrozenFrames = 0;
};
