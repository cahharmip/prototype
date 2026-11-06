#include "EnemyAttackTimeline.h"
#include "../../Engine/Core/ResourceManager.h"

EnemyAttackTimeline::EnemyAttackTimeline(Animator* animator, BaseCollider* hitbox, InterpolationTimelineTrack::ApplyFunc trackTarget, InterpolationTimelineTrack::ResetFunc resetTracking)
	:Timeline((int)ResourceManager::GetInstance().GetAnimationData("monster_swipe").duration)
{
	isLooping = false;

	// Measured from monster_attack_swipe_animation.fbx (scratch/anim_probe, 10/25), share of the clip:
	//   0-40%  wind-up (leans back, hand goes up)   40-45% release   ~48-60% hand slams down in front   65%+ recovery
	// TUNE by feel; the old window (50% -> 100%) kept hitting during the recovery.
	const int trackEnd = (int)(m_duration * 0.42f); // tracking + distance warp stop here: direction is LOCKED from now on
	const int hitboxStart = (int)(m_duration * 0.48f);
	const int hitboxEnd = (int)(m_duration * 0.62f);

	AddTrack(new InterpolationTimelineTrack(0, trackEnd, trackTarget, resetTracking));

	AddTrack(new StateTimelineTrack<bool>(hitboxStart, hitboxEnd,
		true, false,
		[hitbox](const bool& enabled)
		{
			hitbox->SetEnable(enabled);
		}
	));

	AnimationTimelineTrack* animTrack = new AnimationTimelineTrack(animator);
	animTrack->AddClip(&ResourceManager::GetInstance().GetAnimationData("monster_swipe"), 0);
	AddTrack(animTrack);
}
