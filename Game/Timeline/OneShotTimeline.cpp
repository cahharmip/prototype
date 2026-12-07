#include "OneShotTimeline.h"
#include "../../Engine/Core/ResourceManager.h"

namespace
{
	int PartLength(const char* clipName, int clipIn, int clipOut)
	{
		int end = clipOut < 0 ? (int)ResourceManager::GetInstance().GetAnimationData(clipName).duration : clipOut;
		return end - clipIn;
	}
}

OneShotTimeline::OneShotTimeline(Animator* animator, const char* clipName, int clipIn, int clipOut)
	: Timeline(PartLength(clipName, clipIn, clipOut))
{
	isLooping = false;

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData(clipName), 0, clipIn, clipOut);
	animTrack->startFrame = 0;
	animTrack->endFrame = m_duration - 1;
	AddTrack(animTrack);
}
