#include "EnemyHurtTimeline.h"

EnemyHurtTimeline::EnemyHurtTimeline(Animator* animator, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend)
	:Timeline((int)ResourceManager::GetInstance().GetAnimationData("monster_hurt").duration)
{
	isLooping = false;

	AddTrack(new InterpolationTimelineTrack(0, m_duration, applyBend, clearBend));

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("monster_hurt"), 0);
	AddTrack(animTrack);
}
