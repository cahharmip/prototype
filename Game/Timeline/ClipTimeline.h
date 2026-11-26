#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/AnimationTimelineTrack.h"

// One clip, the whole of it, as long as the clip: idle and run loop, a hurt reaction plays once and holds its
// last frame. The same tracks as the legacy PlayerIdle / PlayerRun / PlayerHurt timelines, by clip name, so an actor
// file names the clip instead of a C++ class per clip.
class ClipTimeline : public Timeline
{
public:
	ClipTimeline() = delete;
	ClipTimeline(Animator* animator, const char* clipName, bool loop);
	~ClipTimeline() override = default;
};
