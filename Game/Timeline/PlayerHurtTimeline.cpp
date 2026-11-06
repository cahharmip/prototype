#include "PlayerHurtTimeline.h"
#include "../../Engine/Core/ResourceManager.h"

PlayerHurtTimeline::PlayerHurtTimeline(Animator* animator) : Timeline((int)ResourceManager::GetInstance().GetAnimationData("hurt").duration)
{
	isLooping = false; // plays once, then the Hurt state returns to Neutral

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("hurt"), 0);
	AddTrack(animTrack);
}
