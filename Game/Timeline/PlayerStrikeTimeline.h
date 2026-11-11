#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"
#include "../../Engine/Component/StateTimelineTrack.h"
#include "../../Engine/Component/BaseCollider.h"

// One bare-fist strike: plays one clip, turns its hitbox on for the active frames, opens the cancel window.
// Frames are 60 Hz timeline frames; a track is active in [start, end).
class PlayerStrikeTimeline : public Timeline
{
public:
	struct Frames
	{
		int activeStart; // hitbox on
		int activeEnd;   // hitbox off (exclusive)
		int cancelStart; // from here to the end: dodge / move / next combo hit
	};

	PlayerStrikeTimeline() = delete;
	PlayerStrikeTimeline(Animator* animator, const char* clipName, BaseCollider* hitbox, Frames frames,
		StateTimelineTrack<bool>::ApplyFunc cancelWindow);
	~PlayerStrikeTimeline() override = default;
};
