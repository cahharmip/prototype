#include "AnimationTimelineTrack.h"
#include <algorithm>

AnimationTimelineTrack::AnimationTimelineTrack(AnimationData* data, Animator* animator)
{
	m_animation = data;
	m_animator = animator;
}

void AnimationTimelineTrack::UpdateAt(float frame)
{
	ITimelineTrack::Update((int)frame);
	m_animator->ForceUpdateAnimation(m_animation, (std::min)(frame, (float)endFrame));
}
