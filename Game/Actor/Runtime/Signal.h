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

enum class SignalLifetime { Tick, UntilConsumed, DurationFrames };

struct SignalPayload
{
	GameObject* source = nullptr;
	GameObject* other = nullptr;
	DirectX::XMFLOAT3 position{};
	float value = 0.0f;
	std::string name;
};

struct Signal
{
	std::string id;
	SignalLifetime lifetime = SignalLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f;
	SignalPayload payload;
};

struct SignalDecl
{
	std::string id;
	std::string name;
	SignalLifetime lifetime = SignalLifetime::Tick;
	DurationClock clock = DurationClock::World;
	float durationFrames = 0.0f;
	Signal Make(const SignalPayload& payload = {}) const { return Signal{ id, lifetime, clock, durationFrames, payload }; }
};

class SignalBoard
{
public:
	void Post(const Signal& e) { m_entries.push_back({ e, false, 0.0f }); }

	void BeginTick() { for (Entry& en : m_entries) en.visible = true; }
	void EndTick(const ClockSteps& steps)
	{
		for (size_t i = 0; i < m_entries.size();)
		{
			Entry& en = m_entries[i];
			bool gone = false;
			if (en.visible)
			{
				if (en.signal.lifetime == SignalLifetime::Tick) gone = true;
				else if (en.signal.lifetime == SignalLifetime::DurationFrames)
				{
					en.age += steps.Of(en.signal.clock);
					gone = en.age >= en.signal.durationFrames;
				}
			}
			if (gone) m_entries.erase(m_entries.begin() + i);
			else ++i;
		}
	}

	const Signal* Find(const std::string& id) const
	{
		for (const Entry& en : m_entries) if (en.visible && en.signal.id == id) return &en.signal;
		return nullptr;
	}
	bool Has(const std::string& id) const { return Find(id) != nullptr; }
	int Count(const std::string& id) const
	{
		int n = 0;
		for (const Entry& en : m_entries) n += en.visible && en.signal.id == id ? 1 : 0;
		return n;
	}
	bool Consume(const std::string& id)
	{
		for (size_t i = 0; i < m_entries.size(); ++i)
			if (m_entries[i].visible && m_entries[i].signal.id == id) { m_entries.erase(m_entries.begin() + i); return true; }
		return false;
	}
	std::vector<const Signal*> Visible() const
	{
		std::vector<const Signal*> out;
		for (const Entry& en : m_entries) if (en.visible) out.push_back(&en.signal);
		return out;
	}
	void Clear() { m_entries.clear(); }
	size_t GetSize() const { return m_entries.size(); }

private:
	struct Entry
	{
		Signal signal;
		bool visible = false;
		float age = 0.0f;
	};
	std::vector<Entry> m_entries;
};

inline const char* LifetimeName(SignalLifetime l) { return l == SignalLifetime::Tick ? "tick" : l == SignalLifetime::UntilConsumed ? "untilConsumed" : "durationFrames"; }
inline const char* ClockName(DurationClock c) { return c == DurationClock::Real ? "real" : c == DurationClock::World ? "world" : "owner"; }
inline bool ParseLifetime(const std::string& s, SignalLifetime& out)
{
	if (s == "tick") out = SignalLifetime::Tick;
	else if (s == "untilConsumed") out = SignalLifetime::UntilConsumed;
	else if (s == "durationFrames") out = SignalLifetime::DurationFrames;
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
