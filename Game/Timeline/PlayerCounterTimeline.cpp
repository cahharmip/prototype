#include "PlayerCounterTimeline.h"

namespace
{
	int ClipFrames(const char* name) { return (int)ResourceManager::GetInstance().GetAnimationData(name).duration; }
}

PlayerCounterTimeline::PlayerCounterTimeline(Animator* animator, BaseCollider* hitbox, StateTimelineTrack<bool>::ApplyFunc onArmor)
	:Timeline(ClipFrames("counter_prepare") + ClipFrames("counter_knee"))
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

	// the stance ends on the exact pose the knee starts from, so the two clips join without a snap
	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("counter_prepare"), 0);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("counter_knee"), ClipFrames("counter_prepare"));
	AddTrack(animTrack);
}
