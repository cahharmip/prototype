#pragma once
#include <functional>
#include "ITimelineTrack.h"

class InterpolationTimelineTrack : public ITimelineTrack
{
public:
	using ApplyFunc = std::function<void(float t)>;
	using ResetFunc = std::function<void()>;

	InterpolationTimelineTrack() = delete;
	InterpolationTimelineTrack(int newStartFrame, int newEndFrame, ApplyFunc apply, ResetFunc reset)
		: m_apply(apply), m_reset(reset)
	{
		startFrame = newStartFrame;
		endFrame = newEndFrame;
	}
	~InterpolationTimelineTrack() override = default;

	void Update(int frame) override
	{
		UpdateAt((float)frame);
	}

	void UpdateAt(float frame) override
	{
		if (frame >= startFrame && frame < endFrame)
		{
			float length = (float)(endFrame - startFrame);
			float t = (float)(frame - startFrame) / length;
			if (m_apply != nullptr) m_apply(t);
		}
		else
		{
			Reset();
		}
	}

	void Reset() override
	{
		if (m_reset != nullptr) m_reset();
	}

private:
	ApplyFunc m_apply;
	ResetFunc m_reset;
};