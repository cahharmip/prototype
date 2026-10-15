#include "AnimationTimelineTrack.h"
#include <algorithm>

AnimationTimelineTrack::AnimationTimelineTrack(AnimationData* data, Animator* animator)
{
	m_animation = data;
	m_animator = animator;
}

void AnimationTimelineTrack::Update(int frame)
{
	ITimelineTrack::Update(frame);
	m_animator->ForceUpdateAnimation(m_animation, (std::min)(frame, endFrame));
}
