#include "TimelinePlaylist.h"

void TimelinePlaylist::Init(ID3D11Device* device)
{
}

void TimelinePlaylist::Update(float deltatime)
{
	assert(m_current_timeline);
	if (m_isFreezing)
	{
		m_current_timeline->Update(false);
		m_freeze_counter--;
		if (m_freeze_counter <= 0)
		{
			m_isFreezing = false;
			m_freeze_counter = -1;
		}
	}
	else
	{
		m_current_timeline->Update(true);
	}
}

void TimelinePlaylist::AddTimeline(Timeline* timeline, std::string name)
{
	m_playlist[name] = std::move(timeline);
}

void TimelinePlaylist::Freeze(int frame)
{
	if (m_freeze_counter < frame)
	{
		m_freeze_counter = frame;
	}
	m_isFreezing = true;
}

void TimelinePlaylist::Play(std::string timelineName,bool restartIfAlreadyPlaying)
{
	auto it = m_playlist.find(timelineName);
	if (it == m_playlist.end())
	{
		std::wstring wstr(timelineName.begin(), timelineName.end());
		Debug::Log(L"No animation! name: " + wstr);
		return;
	}

	Timeline* timeline = it->second;

	if (timeline == m_current_timeline)
	{
		if (restartIfAlreadyPlaying) m_current_timeline->Reset();
		return;
	}

	if (m_current_timeline != nullptr)
	{
		m_current_timeline->OnChangeTimeline();
	}

	m_current_timeline = timeline;
	m_current_timeline->Reset();
}

void TimelinePlaylist::BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline)
{
}
