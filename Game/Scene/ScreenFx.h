#pragma once
#include "ScreenFxTuning.h"
#include "SlowWindow.h"
#include <string>
#include <vector>

struct ImDrawList;

// The screen-effect receiver (D-31, D-04): what the player's screen shows on top of the world. The Director TELLS it
// through named actions (screenFx.Play / Stop / PlayHurtFlash in director.json); how each one looks is this
// receiver's business and its numbers are data (fight.json: screenProfiles, hurtFlash). It never reads HP or the
// time scale: what to show comes only from the tells.
// A profile is a named look (colour drain, edge bands, the engine's edge echo), eased in / out over its own frames.
// It knows nothing about why it plays: the slow-mo plays "slowMo", a roar can play its own profile later (D-45).
// Overlapping tells of one profile never cut each other short: each tell is its own window (SlowWindow, the same
// shape the Director's time follows) and the look follows the strongest window that is on.
class ScreenFx
{
public:
	void SetTuning(const ScreenFxTuning* tuning) { m_tune = tuning; }
	bool HasProfile(const std::string& id) const { return m_tune != nullptr && m_tune->FindScreenProfile(id) != nullptr; }

	// tell actions (an unknown profile is refused with a log line: nothing plays)
	void Play(const std::string& profile, const SlowWindow& window); // a window; an open one (UntilStop) lasts until Stop
	void Stop(const std::string& profile);                            // ends the open windows; finite ones run out
	void PlayHurtFlash();                                             // F10: the player's HP just dropped

	void Update(float realDeltaTime); // once per tick, after the Director told it this tick's news
	void Reset();

	// what this frame shows
	float Saturation() const; // 1 = full colour; the strongest drain of the playing profiles
	EdgeEcho Echo() const;    // the strongest playing profile's edge echo, at its strength now (0 = off)
	void DrawHud(ImDrawList* dl, float width, float height) const; // edge bands, under the HP bars
	void DrawDebugUI() const;

private:
	struct Told
	{
		SlowWindow window;
		float time = 0.0f; // real seconds since this tell
	};
	struct Running
	{
		std::string profile;
		std::vector<Told> told; // the windows still on (open, or not yet past their end)
		float strength = 0.0f;  // 0..1, eased per tick toward the strongest window's target
	};
	static void DrawEdgeBands(ImDrawList* dl, float width, float height, DirectX::XMFLOAT3 color, float alpha, float bandShare);

	const ScreenFxTuning* m_tune = nullptr;
	std::vector<Running> m_running;
	int m_hurtAge = -1;          // ticks since the hurt tell, -1 = none
	bool m_hurtFresh = false;    // told this tick: the flash shows its peak on this tick's frame
};
