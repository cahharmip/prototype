#pragma once
#include "../pch.h"
#include "ITimelineTrack.h"

class PlaySpeedTrack;

class Timeline
{
public:
	Timeline() = delete;
	Timeline(int duration);
	virtual ~Timeline() = default;

	void Update(bool advanceUpdate = true);
	void AddTrack(ITimelineTrack* track);
	std::vector<const PlaySpeedTrack*> PlaySpeedWindows() const;
	void OnChangeTimeline();
	void Reset();

	bool IsFinished() const { return m_isFinished; }
	float CurrentFrame() const { return m_current_frame; }

	float playSpeed = 1.0f;
	bool isLooping = true;
	float blendInFrames = -1.0f;
protected:
	std::vector<ITimelineTrack*> m_frameData;
	float m_current_frame = 0.0f;
	int m_duration = 0;
	bool m_isFinished = false;
};