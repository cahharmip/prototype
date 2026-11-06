#include "PlayerRunTimeline.h"

PlayerRunTimeline::PlayerRunTimeline(Animator* animator) : Timeline((int)ResourceManager::GetInstance().GetAnimationData("run").duration)
{
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("run"), 0);
	AddTrack(animTrack);
}
