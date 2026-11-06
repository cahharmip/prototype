#include "EnemyIdleTimeline.h"

EnemyIdleTimeline::EnemyIdleTimeline(Animator* animator) : Timeline((int)ResourceManager::GetInstance().GetAnimationData("roar").duration)
{
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("roar"), 0);
	AddTrack(animTrack);
}
