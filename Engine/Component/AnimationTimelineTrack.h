#pragma once
#include "ITimelineTrack.h"
#include "AnimationData.h"
#include "Animator.h"
#include "../../Types.h"

class AnimationTimelineTrack : public ITimelineTrack
{
public:
	struct Clip
	{
		const AnimationData* data = nullptr;
		int start = 0;    // timeline frame where clip frame clipIn plays
		int clipIn = 0;   // first clip frame used
		int clipOut = 0;  // one past the last clip frame used
		int End() const { return start + (clipOut - clipIn); }
	};

	AnimationTimelineTrack() = delete;
	AnimationTimelineTrack(Animator* animator);
	~AnimationTimelineTrack() override = default;

	// clipOut < 0 = up to the end of the clip
	void AddClip(const AnimationData* data, int start, int clipIn = 0, int clipOut = -1);
	void UpdateAt(float frame) override;

	// The pose at a timeline frame (UpdateAt applies it); nullptr when there is no clip.
	// Points at a baked frame of a clip, or at this track's own blended pose.
	const AnimationFrame* Evaluate(float frame);

	const std::vector<Clip>& GetClips() const { return m_clips; }
private:
	const AnimationFrame* Sample(const Clip& clip, float frame, AnimationFrame& scratch) const;
	
	Animator* m_animator;
	std::vector<Clip> m_clips; // sorted by start
	AnimationFrame m_blended;
	AnimationFrame m_scratchA;
	AnimationFrame m_scratchB;
};