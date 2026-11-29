#include "Timeline.h"
#include "PlaySpeedTrack.h"
#include "../Core/GameTime.h"

Timeline::Timeline(int duration)
{
	m_duration = duration;
}

void Timeline::Update(bool advance_update)
{

	// Two passes, so a frame's result never depends on the order the tracks were added: every track that LEAVES
	// its window on this frame writes its default first, then every track updates. Where one window ends on the
	// frame another starts on the same target (two play-speed windows back to back), the window being entered wins.
	for (auto& track : m_frameData)
	{
		track->LeaveAt(m_current_frame);
	}
	for (auto& track : m_frameData)
	{
		track->UpdateAt(m_current_frame);
	}
	if (!advance_update || m_isFinished) return;

	m_current_frame += playSpeed * GameTime::GetTimeScale();

	if (m_current_frame >= m_duration)
	{
		if (!isLooping)
		{
			m_current_frame = (float)(m_duration - 1);
			m_isFinished = true;
			return;
		}

		m_current_frame -= (float)m_duration;
		for (auto& track : m_frameData)
		{
			if (track->isStarted && !track->isFinised)
			{
				if(track->onEnd != nullptr) track->onEnd();
			}
			track->isStarted = false;
			track->isFinised = false;
		}
	}
}

void Timeline::AddTrack(ITimelineTrack* track)
{
	m_frameData.push_back(std::move(track));
}

std::vector<const PlaySpeedTrack*> Timeline::PlaySpeedWindows() const
{
	std::vector<const PlaySpeedTrack*> windows;
	for (const ITimelineTrack* track : m_frameData)
	{
		if (const PlaySpeedTrack* speed = dynamic_cast<const PlaySpeedTrack*>(track)) windows.push_back(speed);
	}
	return windows;
}

void Timeline::OnChangeTimeline()
{
	for (auto& track : m_frameData)
	{
		if (track->isStarted && !track->isFinised)
		{
			if (track->onEnd != nullptr) track->onEnd();
		}
		track->isStarted = false;
		track->isFinised = false;
		track->Reset();
	}
}

void Timeline::Reset()
{
	for (auto& track : m_frameData)
	{
		track->Reset();
	}
	m_current_frame = 0.0f;
	m_isFinished = false;
}
