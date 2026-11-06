#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"

class EnemyCounterHurtTimeline : public Timeline
{
public:
	EnemyCounterHurtTimeline() = delete;
	EnemyCounterHurtTimeline(Animator* animator, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend);
	~EnemyCounterHurtTimeline() override = default;
	
	static constexpr int kDurationFrames = 120; 
};