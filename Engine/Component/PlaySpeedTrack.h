#pragma once
#include "StateTimelineTrack.h"
#include "Timeline.h"

// A window of the timeline's own play speed (timeline frames per tick). Its own type, not a StateTimelineTrack<float>
// with a lambda, so the timeline can list its speed windows (Timeline::PlaySpeedWindows): data that adds speed
// windows to a built timeline checks them against these and never overlaps one.
class PlaySpeedTrack : public StateTimelineTrack<float>
{
public:
	PlaySpeedTrack(Timeline* timeline, int startFrame, int endFrame, float speed)
		: StateTimelineTrack<float>(startFrame, endFrame, speed, kNormalSpeed,
			[timeline](const float& value) { timeline->playSpeed = value; }),
		m_speed(speed)
	{
	}
	float Speed() const { return m_speed; }

	static constexpr float kNormalSpeed = 1.0f; // outside every window the timeline plays its frames 1 per tick
private:
	float m_speed;
};