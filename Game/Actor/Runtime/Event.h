#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

class GameObject;

enum class DurationClock { Real, World, Owner };

struct ClockSteps
{
	float real = 1.0f;
	float world = 1.0f;
	float owner = 1.0f;
	float Of(DurationClock c) const { return c == DurationClock::Real ? real : c == DurationClock::World ? world : owner; }
};

enum class EventLifetime { Tick, UntilConsumed, DurationFrames };

struct EventPayload
{
	GameObject* source = nullptr;
	GameObject* other = nullptr;
	DirectX::XMFLOAT3 position{};
	float value = 0.0f;
	std::string name;
};

struct Event
{
	std::string id;
	EventLifetime lifetime = EventLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f;
	EventPayload payload;
};

struct EventDecl
{
	std::string id;
	std::string name;
	EventLifetime lifetime = EventLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f;
	Event Make(const EventPayload& payload = {}) const { return Event{ id, lifetime, clock, durationFrames, payload }; }
};

class EventBoard
{
public:
	void Post(const Event& e) { m_entries.push_back({ e, false, 0.0f }); }

	void BeginTick() { for (Entry& en : m_entries) en.visible = true; }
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
	bool Consume(const std::string& id)
	{
		for (size_t i = 0; i < m_entries.size(); ++i)
			if (m_entries[i].visible && m_entries[i].event.id == id) { m_entries.erase(m_entries.begin() + i); return true; }
		return false;
	}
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
		float age = 0.0f;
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
