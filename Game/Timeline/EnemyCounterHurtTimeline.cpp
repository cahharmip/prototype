#include "EnemyCounterHurtTimeline.h"

EnemyCounterHurtTimeline::EnemyCounterHurtTimeline(Animator* animator, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend)
	:Timeline(kDurationFrames)
{
	isLooping = false;

	AddTrack(new InterpolationTimelineTrack(0, kDurationFrames, applyBend, clearBend));

	AnimationData* hurt = &ResourceManager::GetInstance().GetAnimationData("monster_hurt");
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(hurt, 0);
	AddTrack(animTrack);
}
