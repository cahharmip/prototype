#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

class EnemyIdleTimeline : public Timeline
{
public:
	EnemyIdleTimeline() = delete;
	EnemyIdleTimeline(Animator* animator);
	~EnemyIdleTimeline() override = default;
private:
};