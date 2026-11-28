#pragma once

// One slow-motion's shape in time, in REAL seconds from the moment it starts (D-09: the Director's sequences count
// real time). The ONE definition: the Director turns it into the time scale it asks for, the screen receiver into
// how strong its look is, so the two can never drift apart.
//   delay    still normal speed (a counter's hit stop runs at 1x first)
//   hold     fully slowed; < 0 = until told to stop
//   release  back to normal, linearly (a counter's release ramp); 0 = back at once
struct SlowWindow
{
	float delaySeconds = 0.0f;
	float holdSeconds = -1.0f;
	float releaseSeconds = 0.0f;

	enum class Phase { Before, Hold, Release, After };
	bool UntilStop() const { return holdSeconds < 0.0f; }
	float HoldEnd() const { return delaySeconds + holdSeconds; }
	float End() const { return HoldEnd() + releaseSeconds; }
	// where `t` seconds after the start falls; in Release, `releaseShare` = how far back to normal (0 .. 1)
	Phase At(float t, float& releaseShare) const
	{
		releaseShare = 0.0f;
		if (t < delaySeconds) return Phase::Before;
		if (UntilStop() || t < HoldEnd()) return Phase::Hold;
		if (t < End()) { releaseShare = (t - HoldEnd()) / releaseSeconds; return Phase::Release; } // t < End: release > 0
		return Phase::After;
	}
};
