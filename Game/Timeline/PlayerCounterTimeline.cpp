#include "PlayerCounterTimeline.h"

PlayerCounterTimeline::PlayerCounterTimeline(Animator* animator, BaseCollider* hitbox, StateTimelineTrack<bool>::ApplyFunc onArmor)
	:Timeline((int)ResourceManager::GetInstance().GetAnimationData("counter_slash").duration)
{
	isLooping = false;

	const int activeStart = kStartupFrames;
	const int activeEnd = kStartupFrames + kActiveFrames;

	AddTrack(new StateTimelineTrack<bool>(activeStart, activeEnd,
		true, false,
		[hitbox](const bool& enabled)
		{
			hitbox->SetEnable(enabled);
		}
	));

	AddTrack(new StateTimelineTrack<bool>(activeStart, activeEnd,
		true, false,
		onArmor
	));

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("counter_slash"), 0);
	AddTrack(animTrack);
}
