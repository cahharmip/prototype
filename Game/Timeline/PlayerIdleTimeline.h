#pragma once
#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class PlayerIdleTimeline : public Timeline
{
public:
	PlayerIdleTimeline() = delete;
	PlayerIdleTimeline(Animator* animator);
	~PlayerIdleTimeline() override = default;
private:
};