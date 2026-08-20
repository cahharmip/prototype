#pragma once
#include "ITimelineTrack.h"
#include "AnimationData.h"
#include "Animator.h"
#include "../../Types.h"

class AnimationTimelineTrack : public ITimelineTrack
{
public:
	AnimationTimelineTrack() = delete;
	AnimationTimelineTrack(AnimationData* data, Animator* animator);
	~AnimationTimelineTrack() override = default;

	void Update(int frame) override;
private:
	AnimationData* m_animation;
	Animator* m_animator;
};