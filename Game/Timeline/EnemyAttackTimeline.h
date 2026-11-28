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

	// the swipe's hitbox window [start, end) in 60 Hz timeline frames; a share of the clip, so known only once built
	int HitboxStart() const { return m_hitboxStart; }
	int HitboxEnd() const { return m_hitboxEnd; }
private:
	int m_hitboxStart = 0;
	int m_hitboxEnd = 0;
};
