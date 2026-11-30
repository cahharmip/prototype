#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"

// The stagger: the hurt clip, with the spine bend over its first bendFrames (then the clip plays clean)
class EnemyHurtTimeline : public Timeline
{
public:
	EnemyHurtTimeline() = delete;
	EnemyHurtTimeline(Animator* animator, int bendFrames, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend);
	~EnemyHurtTimeline() override = default;
};
