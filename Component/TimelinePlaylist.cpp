#include "TimelinePlaylist.h"

void TimelinePlaylist::Init(ID3D11Device* device)
{
}

void TimelinePlaylist::Update(float deltatime)
{
	assert(m_current_timeline);
	m_current_timeline->Update();
}

void TimelinePlaylist::AddTimeline(Timeline* timeline, std::string name)
{
	m_playlist[name] = std::move(timeline);
}

void TimelinePlaylist::Play(std::string timelineName)
{
	m_current_timeline = m_playlist[timelineName];
}

void TimelinePlaylist::BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline)
{
}
