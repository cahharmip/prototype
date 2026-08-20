#include "AnimationTimelineTrack.h"

AnimationTimelineTrack::AnimationTimelineTrack(AnimationData* data, Animator* animator)
{
	m_animation = data;
	m_animator = animator;
	m_animator->IsOverrideUpdate = true;
}

void AnimationTimelineTrack::Update(int frame)
{
	ITimelineTrack::Update(frame);
	m_animator->ForceUpdateAnimation(m_animation, frame);
}
