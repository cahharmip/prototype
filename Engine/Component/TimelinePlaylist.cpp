#include "TimelinePlaylist.h"
#include "Animator.h"
#include "../Core/GameObject.h"
#include "../Core/GameTime.h"

void TimelinePlaylist::Init(ID3D11Device* device)
{
}

void TimelinePlaylist::Update(float deltatime)
{
	assert(m_current_timeline);
	// a running crossfade moves with game time: stopped by hit stop, slowed by slow motion
	if (Animator* animator = owner != nullptr ? owner->GetComponent<Animator>() : nullptr)
	{
		animator->AdvanceBlend(IsFrozen() ? 0.0f : GameTime::GetTimeScale());
	}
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

bool TimelinePlaylist::AddTimeline(Timeline* timeline, std::string name)
{
	if (Has(name))
	{
		Debug::Log(L"TimelinePlaylist: \"" + std::wstring(name.begin(), name.end()) + L"\" is taken, the new timeline is refused\n");
		delete timeline;
		return false;
	}
	m_playlist[name] = timeline;
	return true;
}

bool TimelinePlaylist::Replace(const std::string& name, Timeline* timeline)
{
	auto it = m_playlist.find(name);
	if (it == m_playlist.end() || it->second == m_current_timeline)
	{
		Debug::Log(L"TimelinePlaylist: \"" + std::wstring(name.begin(), name.end()) + L"\" is " +
			(it == m_playlist.end() ? L"unknown" : L"playing") + L", the new timeline is refused\n");
		delete timeline;
		return false;
	}
	delete it->second;
	it->second = timeline;
	return true;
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
		if (restartIfAlreadyPlaying)
		{
			BlendTimeline(m_current_timeline, timeline); // a restart (dodge again, combo step) blends too
			m_current_timeline->Reset();
		}
		return;
	}

	if (m_current_timeline != nullptr)
	{
		m_current_timeline->OnChangeTimeline();
	}

	BlendTimeline(m_current_timeline, timeline);
	m_current_timeline = timeline;
	m_current_timeline->Reset();
}

// Crossfade from the pose on screen into the new timeline. The clips inside one timeline already crossfade
// where they overlap (AnimationTimelineTrack); this covers the change from one timeline to another.
void TimelinePlaylist::BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline)
{
	if (fromTimeline == nullptr || toTimeline == nullptr || owner == nullptr) return; // the very first timeline: nothing to blend from
	Animator* animator = owner->GetComponent<Animator>();
	if (animator == nullptr) return;
	animator->StartBlend(toTimeline->blendInFrames >= 0.0f ? toTimeline->blendInFrames : m_blendFrames);
}
