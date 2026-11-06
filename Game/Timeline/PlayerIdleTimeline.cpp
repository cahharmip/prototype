#include "PlayerIdleTimeline.h"

PlayerIdleTimeline::PlayerIdleTimeline(Animator* animator) : Timeline((int)ResourceManager::GetInstance().GetAnimationData("idle").duration)
{
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("idle"), 0);
	AddTrack(animTrack);
}
