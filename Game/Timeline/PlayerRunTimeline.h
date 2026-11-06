#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class PlayerRunTimeline : public Timeline
{
public:
	PlayerRunTimeline() = delete;
	PlayerRunTimeline(Animator* animator);
	~PlayerRunTimeline() override = default;
private:
};