#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class ClipTimeline : public Timeline
{
public:
	ClipTimeline() = delete;
	ClipTimeline(Animator* animator, const char* clipName, bool loop);
	~ClipTimeline() override = default;
};
