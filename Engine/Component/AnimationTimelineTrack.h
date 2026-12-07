#pragma once
#include "ITimelineTrack.h"
#include "AnimationData.h"
#include "Animator.h"
#include "../Types.h"

class AnimationTimelineTrack : public ITimelineTrack
{
public:
	struct Clip
	{
		const AnimationData* data = nullptr;
		int start = 0;
		int clipIn = 0;
		int clipOut = 0;
		int End() const { return start + (clipOut - clipIn); }
	};

	AnimationTimelineTrack() = delete;
	AnimationTimelineTrack(Animator* animator);
	~AnimationTimelineTrack() override = default;

	void AddClip(const AnimationData* data, int start, int clipIn = 0, int clipOut = -1);
	void UpdateAt(float frame) override;

	const AnimationFrame* Evaluate(float frame);

	const std::vector<Clip>& GetClips() const { return m_clips; }
private:
	const AnimationFrame* Sample(const Clip& clip, float frame, AnimationFrame& scratch) const;
	
	Animator* m_animator;
	std::vector<Clip> m_clips;
	AnimationFrame m_blended;
	AnimationFrame m_scratchA;
	AnimationFrame m_scratchB;
};