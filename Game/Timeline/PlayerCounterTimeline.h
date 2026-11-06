#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"

class PlayerCounterTimeline : public Timeline
{
public:
	PlayerCounterTimeline() = delete;
	PlayerCounterTimeline(Animator* animator, BaseCollider* hitbox, StateTimelineTrack<bool>::ApplyFunc onArmor);
	~PlayerCounterTimeline() = default;

	static constexpr int kStartupFrames = 47;
	static constexpr int kActiveFrames = 8;
};