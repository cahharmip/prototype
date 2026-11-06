#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class PlayerHurtTimeline : public Timeline
{
public:
	PlayerHurtTimeline() = delete;
	PlayerHurtTimeline(Animator* animator);
	~PlayerHurtTimeline() override = default;
};
