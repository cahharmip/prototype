#pragma once
#include "ITimelineTrack.h"
#include "../../Types.h"

class EventTimelineTrack : public ITimelineTrack
{
public:
	EventTimelineTrack() = delete;
	EventTimelineTrack(int startFrame, int EndFrame, onStartFunc newOnStart, onEndFunc newOnEnd);
	~EventTimelineTrack() override = default;
	void Update(int frame) override;
	void Reset() override;
private:
};