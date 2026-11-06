#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

// Plays ONE clip once and holds its last frame. For simple reactions that need no extra tracks (death, ...).
// clipIn / clipOut cut a part of the clip (clipOut < 0 = to the end). Set isLooping = true to loop it (run, strafe).
class OneShotTimeline : public Timeline
{
public:
	OneShotTimeline() = delete;
	OneShotTimeline(Animator* animator, const char* clipName, int clipIn = 0, int clipOut = -1);
	~OneShotTimeline() override = default;
};
