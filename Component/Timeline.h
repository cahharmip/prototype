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
	int playSpeed = 1;
protected:
	std::vector<ITimelineTrack*> m_frameData;
	int m_current_frame = 0;
	int m_duration = 0;
};