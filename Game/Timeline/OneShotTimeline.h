#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class OneShotTimeline : public Timeline
{
public:
	OneShotTimeline() = delete;
	OneShotTimeline(Animator* animator, const char* clipName, int clipIn = 0, int clipOut = -1);
	~OneShotTimeline() override = default;
};
