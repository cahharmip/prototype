#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"

class EnemyHurtTimeline : public Timeline
{
public:
	EnemyHurtTimeline() = delete;
	EnemyHurtTimeline(Animator* animator, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend);
	~EnemyHurtTimeline() override = default;

	static constexpr int kDurationFrames = 18; // about 0.3 s at 60 fps, tune by eye
};
