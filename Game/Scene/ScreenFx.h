#pragma once
#include "FightTuning.h"
#include <string>
#include <vector>

struct ImDrawList;

// How long a screen profile plays, in REAL seconds from the tell (the Director's own sequences count real time,
// so the look starts and ends on the same tick as the time it goes with).
//   delay   nothing yet (a counter's hit stop runs at 1x first)
//   hold    full strength; < 0 = until Stop(profile)
//   release falls linearly back to nothing (a counter's release ramp); 0 = it ends at once
struct ScreenFxWindow
{
	float delaySeconds = 0.0f;
	float holdSeconds = -1.0f;
	float releaseSeconds = 0.0f;
};

// The screen-effect receiver (D-31, D-04): what the player's screen shows on top of the world. The Director TELLS it
// through named verbs (screenFx.Play / Stop / PlayHurtFlash in director.json); how each one looks is this
// receiver's business and its numbers are data (fight.json: screenProfiles, hurtFlash). It never reads HP or the
// time scale: what to show comes only from the tells.
// A profile is a named look (colour drain, edge bands, the engine's edge echo), eased in / out over its own frames.
// It knows nothing about why it plays: the slow-mo plays "slowMo", a roar can play its own profile later (D-45).
class ScreenFx
{
public:
	void SetTuning(const FightTuning* tuning) { m_tune = tuning; }
	bool HasProfile(const std::string& id) const { return m_tune != nullptr && m_tune->FindScreenProfile(id) != nullptr; }

	// tell verbs
	void Play(const std::string& profile, const ScreenFxWindow& window); // again while playing: a new window, no pop
	void Stop(const std::string& profile);                               // eases out from where it is
	void PlayHurtFlash();                                                // F10: the player's HP just dropped

	void Update(float realDeltaTime); // once per tick, after the Director told it this tick's news
	void Reset();

	// what this frame shows
	float Saturation() const; // 1 = full colour; the strongest drain of the playing profiles
	EdgeEcho Echo() const;    // the strongest playing profile's edge echo, at its strength now (0 = off)
	void DrawHud(ImDrawList* dl, float width, float height) const; // edge bands, under the HP bars
	void DrawDebugUI() const;

private:
	struct Running
	{
		std::string profile;
		ScreenFxWindow window;
		float time = 0.0f;     // real seconds since the tell
		float strength = 0.0f; // 0..1, eased per tick toward the window's target
		bool stopped = false;
	};
	float Target(const Running& r) const;
	static void DrawEdgeBands(ImDrawList* dl, float width, float height, DirectX::XMFLOAT3 color, float alpha, float bandShare);

	const FightTuning* m_tune = nullptr;
	std::vector<Running> m_running;
	int m_hurtAge = -1;          // ticks since the hurt tell, -1 = none
	bool m_hurtFresh = false;    // told this tick: the flash shows its peak on this tick's frame
};
