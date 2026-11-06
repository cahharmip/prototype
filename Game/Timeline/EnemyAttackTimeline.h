#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"

class EnemyAttackTimeline : public Timeline
{
public:
	EnemyAttackTimeline() = delete;
	EnemyAttackTimeline(Animator* animator, BaseCollider* hitbox,
		InterpolationTimelineTrack::ApplyFunc trackTarget, InterpolationTimelineTrack::ResetFunc resetTracking);
	~EnemyAttackTimeline() override = default;
};
