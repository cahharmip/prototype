#pragma once
#include <string>
#include <vector>

class BaseCollider;
class TimelinePlaylist;

// The two holds a hit body can be put in, so a moment plays out on it:
//   counter hold  a counter verdict freezes it on its attacking frame until the Director's counter sequence lets go
//                 (ReleaseCounterHold), or by itself after counterMaxFrames (a safety)
//   Fury hold     another actor's Fury holds it (the Director's HoldForFury .. ReleaseFuryHold): no time for its parts,
//                 its pose frozen, until released
// While either holds, its attack boxes stay off: its frozen timeline still writes its frame's hitbox state. Neither is
// a hit stop: a body reaction keeps easing off under them (HitStopped). Its numbers are the actor file's "holds".
class HitHolds
{
public:
	struct Tuning
	{
		int counterMaxFrames = 240; // a counter hold lets go by itself after this many ticks
		int furyFreezeFrames = 2;   // re-armed every held tick, so only ReleaseFuryHold ends the Fury hold
	};

	// its "holds" section (problems are logged with the file's name); no section = the defaults above
	void Read(const std::string& actorFile);

	void StartCounterHold(TimelinePlaylist& playlist);
	bool ReleaseCounterHold(TimelinePlaylist& playlist); // false = it was not held
	void HoldForFury(TimelinePlaylist& playlist);
	void ReleaseFuryHold(TimelinePlaylist& playlist);
	bool IsFuryHeld() const { return m_furyHeld; }

	// the time its parts get this tick: none while a Fury holds it, unless it is reacting (a Fury strike's hurt plays)
	float BodyTime(float deltaTime, bool reacting) const { return m_furyHeld && !reacting ? 0.0f : deltaTime; }
	// after its parts updated this tick: the Fury freeze re-armed (a hit stop on it replaced the freeze with a short
	// one), the attack boxes kept off. True = the counter hold ran out now: the owner releases it as the Director would
	bool AfterUpdate(TimelinePlaylist& playlist, const std::vector<BaseCollider*>& attackBoxes, bool reacting);
	// frozen by a hit stop, not by a hold: a body reaction holds still in a hit stop, keeps easing off under a hold
	bool HitStopped(const TimelinePlaylist& playlist) const;

private:
	// the counter freeze runs a little past the safety release, so a release (the Director's or its own) ends it
	static constexpr int kCounterFreezeMargin = 10;

	Tuning m_tuning;
	bool m_counterHeld = false;
	bool m_furyHeld = false;
	int m_counterHeldFrames = 0;
};
