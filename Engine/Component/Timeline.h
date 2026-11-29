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
	// its own play-speed windows, so data that adds windows later can check them against these
	std::vector<const PlaySpeedTrack*> PlaySpeedWindows() const;
	void OnChangeTimeline();
	void Reset();

	bool IsFinished() const { return m_isFinished; }
	float CurrentFrame() const { return m_current_frame; }

	float playSpeed = 1.0f; //frames per tick at normal speed
	bool isLooping = true;
	float blendInFrames = -1.0f; // crossfade into this timeline over this many frames; < 0 = the playlist's default
protected:
	std::vector<ITimelineTrack*> m_frameData;
	float m_current_frame = 0.0f; // fractional in slow motion
	int m_duration = 0;
	bool m_isFinished = false;
};