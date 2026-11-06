#pragma once
#include "../../pch.h"
#include "ITimelineTrack.h"

class Timeline
{
public:
	Timeline() = delete;
	Timeline(int duration);
	virtual ~Timeline() = default;

	void Update(bool advanceUpdate = true);
	void AddTrack(ITimelineTrack* track);
	void OnChangeTimeline();
	void Reset();

	bool IsFinished() const { return m_isFinished; }

	float playSpeed = 1.0f; //frames per tick at normal speed
	bool isLooping = true;
protected:
	std::vector<ITimelineTrack*> m_frameData;
	float m_current_frame = 0.0f; // fractional in slow motion
	int m_duration = 0;
	bool m_isFinished = false;
};