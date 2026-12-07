#pragma once

struct SlowWindow
{
	float delaySeconds = 0.0f;
	float holdSeconds = -1.0f;
	float releaseSeconds = 0.0f;

	enum class Phase { Before, Hold, Release, After };
	bool UntilStop() const { return holdSeconds < 0.0f; }
	float HoldEnd() const { return delaySeconds + holdSeconds; }
	float End() const { return HoldEnd() + releaseSeconds; }
	Phase At(float t, float& releaseShare) const
	{
		releaseShare = 0.0f;
		if (t < delaySeconds) return Phase::Before;
		if (UntilStop() || t < HoldEnd()) return Phase::Hold;
		if (t < End()) { releaseShare = (t - HoldEnd()) / releaseSeconds; return Phase::Release; }
		return Phase::After;
	}
};
