#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

class GameObject;

// D-09: every duration declares its clock.
//   real  = wall ticks (1 per tick, a hit stop or slow motion never stretches it)
//   world = the world's time scale (slow motion slows it)
//   owner = the owner's own time (today the same as world; S3b gives every actor its own channel)
enum class DurationClock { Real, World, Owner };

// How many frames@60 each clock advanced this tick. The caller fills it once per tick from GameTime (S3b swaps
// where the numbers come from; nothing that counts frames changes).
struct ClockSteps
{
	float real = 1.0f;
	float world = 1.0f;
	float owner = 1.0f;
	float Of(DurationClock c) const { return c == DurationClock::Real ? real : c == DurationClock::World ? world : owner; }
};

// D-08: ONE event type, with a lifetime. It replaces Told / Verdict / Report: actors post to the Director's inbox,
// the Director and the Status resolver post to actor boards.
//   tick          = seen by exactly one behavior tick of the board's owner, then gone (D-09: consumed per tick)
//   untilConsumed = stays until a Consume(event) action (or C++ Consume) takes it
//   durationFrames = stays for that many frames on its clock (a row can still Consume it earlier)
enum class EventLifetime { Tick, UntilConsumed, DurationFrames };

struct EventPayload
{
	GameObject* source = nullptr; // who caused it (the attacker, the poster)
	GameObject* other = nullptr;  // the other side (the victim ...), may be null
	DirectX::XMFLOAT3 position{}; // where it happened, when that means something (a slam's centre)
	float value = 0.0f;           // one number (damage dealt ...)
	std::string name;             // which one, when the id alone doesn't say (an enemy attack: "attack_pattern3.slam")
};

struct Event
{
	std::string id; // stable id, e.g. "PerfectDodged"
	EventLifetime lifetime = EventLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f; // DurationFrames only
	EventPayload payload;
};

// A declared event (actor file "events", or a resolver's own list): id + display name + its lifetime.
struct EventDecl
{
	std::string id;
	std::string name;
	EventLifetime lifetime = EventLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f;
	Event Make(const EventPayload& payload = {}) const { return Event{ id, lifetime, clock, durationFrames, payload }; }
};

// One actor's event board (or the Director's inbox: same type). A posted event becomes visible at the owner's
// next BeginTick, so an event posted in the middle of a tick (by a resolver after the actor already ran, or by the
// actor's own action) is never missed and never seen twice.
class EventBoard
{
public:
	void Post(const Event& e) { m_entries.push_back({ e, false, 0.0f }); }

	void BeginTick() { for (Entry& en : m_entries) en.visible = true; }
	// tick events that were visible this tick are used up; durations count down on their own clock
	void EndTick(const ClockSteps& steps)
	{
		for (size_t i = 0; i < m_entries.size();)
		{
			Entry& en = m_entries[i];
			bool gone = false;
			if (en.visible)
			{
				if (en.event.lifetime == EventLifetime::Tick) gone = true;
				else if (en.event.lifetime == EventLifetime::DurationFrames)
				{
					en.age += steps.Of(en.event.clock);
					gone = en.age >= en.event.durationFrames;
				}
			}
			if (gone) m_entries.erase(m_entries.begin() + i);
			else ++i;
		}
	}

	const Event* Find(const std::string& id) const
	{
		for (const Entry& en : m_entries) if (en.visible && en.event.id == id) return &en.event;
		return nullptr;
	}
	bool Has(const std::string& id) const { return Find(id) != nullptr; }
	int Count(const std::string& id) const
	{
		int n = 0;
		for (const Entry& en : m_entries) n += en.visible && en.event.id == id ? 1 : 0;
		return n;
	}
	bool Consume(const std::string& id) // the oldest visible one
	{
		for (size_t i = 0; i < m_entries.size(); ++i)
			if (m_entries[i].visible && m_entries[i].event.id == id) { m_entries.erase(m_entries.begin() + i); return true; }
		return false;
	}
	// every visible event, oldest first (the Director walks its inbox with this)
	std::vector<const Event*> Visible() const
	{
		std::vector<const Event*> out;
		for (const Entry& en : m_entries) if (en.visible) out.push_back(&en.event);
		return out;
	}
	void Clear() { m_entries.clear(); }
	size_t Size() const { return m_entries.size(); }

private:
	struct Entry
	{
		Event event;
		bool visible = false;
		float age = 0.0f; // frames on its clock, DurationFrames only
	};
	std::vector<Entry> m_entries;
};

inline const char* LifetimeName(EventLifetime l) { return l == EventLifetime::Tick ? "tick" : l == EventLifetime::UntilConsumed ? "untilConsumed" : "durationFrames"; }
inline const char* ClockName(DurationClock c) { return c == DurationClock::Real ? "real" : c == DurationClock::World ? "world" : "owner"; }
inline bool ParseLifetime(const std::string& s, EventLifetime& out)
{
	if (s == "tick") out = EventLifetime::Tick;
	else if (s == "untilConsumed") out = EventLifetime::UntilConsumed;
	else if (s == "durationFrames") out = EventLifetime::DurationFrames;
	else return false;
	return true;
}
inline bool ParseClock(const std::string& s, DurationClock& out)
{
	if (s == "real") out = DurationClock::Real;
	else if (s == "world") out = DurationClock::World;
	else if (s == "owner") out = DurationClock::Owner;
	else return false;
	return true;
}
