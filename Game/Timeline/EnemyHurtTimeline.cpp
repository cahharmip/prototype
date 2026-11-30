#include "EnemyHurtTimeline.h"
#include <algorithm>

EnemyHurtTimeline::EnemyHurtTimeline(Animator* animator, int bendFrames, InterpolationTimelineTrack::ApplyFunc applyBend, InterpolationTimelineTrack::ResetFunc clearBend)
	:Timeline((int)ResourceManager::GetInstance().GetAnimationData("monster_hurt").duration)
{
	isLooping = false;

	// a short bend at the impact, not one held over the whole clip (that read as a frozen pose melting back)
	AddTrack(new InterpolationTimelineTrack(0, (std::min)(bendFrames, m_duration), applyBend, clearBend));

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("monster_hurt"), 0);
	AddTrack(animTrack);
}
