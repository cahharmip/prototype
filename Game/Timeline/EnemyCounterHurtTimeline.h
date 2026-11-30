#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"

// Countered: the hurt clip held for kDurationFrames (how long the Countered state lasts), with the spine bend over
// its first bendFrames
class EnemyCounterHurtTimeline : public Timeline
{
public:
	EnemyCounterHurtTimeline() = delete;
	EnemyCounterHurtTimeline(Animator* animator, int bendFrames, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend);
	~EnemyCounterHurtTimeline() override = default;

	static constexpr int kDurationFrames = 120;
};
