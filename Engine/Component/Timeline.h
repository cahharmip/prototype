#pragma once
#include "../pch.h"
#include "ITimelineTrack.h"

class Timeline
{
public:
	Timeline() = delete;
	Timeline(int duration);
	virtual ~Timeline() = default;

	void Update(bool advanceUpdate = true);
	void AddTrack(ITimelineTrack* track);
	// Tracks update in list order, so where one window ENDS on the frame another STARTS on the same target, the
	// ending one must come first: its exit write (the default) would otherwise land after the next window's value.
	// For windows added to a built timeline that end where one of its own windows begins.
	void AddTrackFirst(ITimelineTrack* track);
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