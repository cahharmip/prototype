#include "ClipTimeline.h"
#include "../../Engine/Core/ResourceManager.h"

ClipTimeline::ClipTimeline(Animator* animator, const char* clipName, bool loop)
	: Timeline((int)ResourceManager::GetInstance().GetAnimationData(clipName).duration)
{
	isLooping = loop;
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData(clipName), 0);
	AddTrack(animTrack);
}
