#pragma once

struct SlowWindow
{
	float delaySeconds = 0.0f;
	float holdSeconds = -1.0f;
	float releaseSeconds = 0.0f;

	enum class Phase { Before, Hold, Release, After };
	bool UntilStop() const { return holdSeconds < 0.0f; }
	float GetHoldEnd() const { return delaySeconds + holdSeconds; }
	float GetEnd() const { return GetHoldEnd() + releaseSeconds; }
	Phase At(float t, float& releaseShare) const
	{
		releaseShare = 0.0f;
		if (t < delaySeconds) return Phase::Before;
		if (UntilStop() || t < GetHoldEnd()) return Phase::Hold;
		if (t < GetEnd()) { releaseShare = (t - GetHoldEnd()) / releaseSeconds; return Phase::Release; }
		return Phase::After;
	}
};
