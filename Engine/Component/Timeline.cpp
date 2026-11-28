#include "Timeline.h"
#include "../Core/GameTime.h"

Timeline::Timeline(int duration)
{
	m_duration = duration;
}

void Timeline::Update(bool advance_update)
{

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

void Timeline::AddTrackFirst(ITimelineTrack* track)
{
	m_frameData.insert(m_frameData.begin(), track);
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
