#include "AnimationTimelineTrack.h"
#include <algorithm>
#include <cmath>

AnimationTimelineTrack::AnimationTimelineTrack(Animator* animator) : m_animator(animator)
{
}

void AnimationTimelineTrack::AddClip(const AnimationData* data, int start, int clipIn, int clipOut)
{
	if (data == nullptr || data->IsEmpty()) return;
	int frames = (int)data->duration;
	Clip clip;
	clip.data = data;
	clip.start = start;
	clip.clipIn = std::clamp(clipIn, 0, frames - 1);
	clip.clipOut = clipOut < 0 ? frames : std::clamp(clipOut, clip.clipIn + 1, frames);
	m_clips.push_back(clip);
	std::stable_sort(m_clips.begin(), m_clips.end(), [](const Clip& a, const Clip& b) { return a.start < b.start; });
	endFrame = (std::max)(endFrame, clip.End() - 1);
}

void AnimationTimelineTrack::UpdateAt(float frame)
{
	ITimelineTrack::Update((int)frame);
	const AnimationFrame* pose = Evaluate(frame);
	if (pose != nullptr && m_animator != nullptr) m_animator->ApplyPose(*pose);
}

const AnimationFrame* AnimationTimelineTrack::Sample(const Clip& clip, float frame, AnimationFrame& scratch) const
{
	float clipFrame = std::clamp(clip.clipIn + (frame - clip.start), (float)clip.clipIn, (float)(clip.clipOut - 1));
	return &clip.data->SampleFrame(clipFrame, scratch);
}

const AnimationFrame* AnimationTimelineTrack::Evaluate(float frame)
{
	if (m_clips.empty()) return nullptr;

	// the last two clips that cover this frame (sorted by start: the later one is fading in)
	const Clip* prev = nullptr;
	const Clip* next = nullptr;
	for (const Clip& clip : m_clips)
	{
		if (frame >= clip.start && frame < clip.End())
		{
			prev = next;
			next = &clip;
		}
	}

	if (next == nullptr)
	{
		// between or around the clips: hold the nearest edge
		if (frame < m_clips.front().start) return Sample(m_clips.front(), (float)m_clips.front().start, m_scratchA);
		const Clip* ended = &m_clips.front();
		for (const Clip& clip : m_clips)
			if (clip.End() <= frame && clip.End() >= ended->End()) ended = &clip;
		return Sample(*ended, (float)(ended->End() - 1), m_scratchA);
	}
	if (prev == nullptr) return Sample(*next, frame, m_scratchA);

	// crossfade over the overlap [next.start, prev.End())
	float span = (float)(prev->End() - next->start);
	float weight = span > 0.0f ? std::clamp((frame - next->start) / span, 0.0f, 1.0f) : 1.0f;
	const AnimationFrame* a = Sample(*prev, frame, m_scratchA);
	const AnimationFrame* b = Sample(*next, frame, m_scratchB);
	AnimationData::BlendPose(*a, *b, weight, m_blended);
	next->data->ComputeModelSpacePose(m_blended);
	return &m_blended;
}