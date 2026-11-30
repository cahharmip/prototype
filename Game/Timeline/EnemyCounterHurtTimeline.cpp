#include "EnemyCounterHurtTimeline.h"
#include <algorithm>

EnemyCounterHurtTimeline::EnemyCounterHurtTimeline(Animator* animator, int bendFrames, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend)
	:Timeline(kDurationFrames)
{
	isLooping = false;

	AddTrack(new InterpolationTimelineTrack(0, (std::min)(bendFrames, kDurationFrames), applyBend, clearBend));

	AnimationData* hurt = &ResourceManager::GetInstance().GetAnimationData("monster_hurt");
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(hurt, 0);
	AddTrack(animTrack);
}
