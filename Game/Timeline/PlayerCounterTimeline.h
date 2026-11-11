#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"

// Bare-fist counter: counter_prepare (16 f, sinks into the coil) then counter_knee (released from the coil,
// contact on its frame 14), so the knee lands on timeline frame 30. Armor + hitbox are on around the contact.
class PlayerCounterTimeline : public Timeline
{
public:
	PlayerCounterTimeline() = delete;
	PlayerCounterTimeline(Animator* animator, BaseCollider* hitbox, StateTimelineTrack<bool>::ApplyFunc onArmor);
	~PlayerCounterTimeline() = default;

	static constexpr int kStartupFrames = 28; // knee contact at 30 (16 stance + 14)
	static constexpr int kActiveFrames = 6;
};
