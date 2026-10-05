#include "EventTimelineTrack.h"

EventTimelineTrack::EventTimelineTrack(int newStartFrame, int newEndFrame, onStartFunc newOnStart, onEndFunc newOnEnd)
{
	startFrame = newStartFrame;
	endFrame = newEndFrame;
	onStart = newOnStart;
	onEnd = newOnEnd;
}

void EventTimelineTrack::Update(int frame)
{
	ITimelineTrack::Update(frame);
}

void EventTimelineTrack::Reset()
{
}
