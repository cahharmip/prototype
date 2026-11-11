#include "PlayerStrikeTimeline.h"
#include "../../Engine/Core/ResourceManager.h"

PlayerStrikeTimeline::PlayerStrikeTimeline(Animator* animator, const char* clipName, BaseCollider* hitbox, Frames frames,
	StateTimelineTrack<bool>::ApplyFunc cancelWindow)
	: Timeline((int)ResourceManager::GetInstance().GetAnimationData(clipName).duration)
{
	isLooping = false;

	AddTrack(new StateTimelineTrack<bool>(frames.cancelStart, m_duration,
		true, false,
		cancelWindow
	));

	AddTrack(new StateTimelineTrack<bool>(frames.activeStart, frames.activeEnd,
		true, false,
		[hitbox](const bool& enabled) { hitbox->SetEnable(enabled); }
	));

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData(clipName), 0);
	AddTrack(animTrack);
}
