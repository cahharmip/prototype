#pragma once
#include "StateTimelineTrack.h"
#include "Timeline.h"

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

	static constexpr float kNormalSpeed = 1.0f;
private:
	float m_speed;
};