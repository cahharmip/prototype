#pragma once
#include <unordered_map>
#include "Component.h"
#include "Timeline.h"

class TimelinePlaylist : public Component
{
public:
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
	void Play(std::string timelineName, bool restartIfAlreadyPlaying = false);
	// false (and the timeline is deleted) when the name is taken: the first one stays. A silent overwrite would leave
	// the earlier owner playing someone else's tracks, so callers check Has() first and report their own problem.
	bool AddTimeline(Timeline* timeline, std::string name);
	bool Has(const std::string& timelineName) const { return m_playlist.count(timelineName) != 0; }
	// the timeline playing now has this name (Replace refuses it then)
	bool IsCurrent(const std::string& timelineName) const
	{
		auto it = m_playlist.find(timelineName);
		return it != m_playlist.end() && it->second == m_current_timeline;
	}
	// a new timeline under a name that has one (a file read again): the old one is deleted. false (and the new one is
	// deleted) when the name is unknown or the old one is playing now: its tracks would vanish mid-play.
	bool Replace(const std::string& name, Timeline* timeline);
	void Freeze(int frame);
	void Unfreeze() { m_isFreezing = false; m_freeze_counter = -1; } // ends any freeze now

	bool IsCurrentFinished() const { return m_current_timeline != nullptr && m_current_timeline->IsFinished(); }
	float CurrentFrame() const { return m_current_timeline != nullptr ? m_current_timeline->CurrentFrame() : 0.0f; }
	bool IsFrozen() const { return m_isFreezing && m_freeze_counter > 0; } // hit stop is running
	void SetBlendFrames(float frames) { m_blendFrames = frames; }
	float& BlendFrames() { return m_blendFrames; } // for an F1 slider
private:
	void BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline);
	std::unordered_map<std::string, Timeline*> m_playlist;
	Timeline* m_current_timeline = nullptr;
	bool m_isFreezing = true;
	int m_freeze_counter = -1;
	float m_blendFrames = 6.0f; // default crossfade when the timeline changes (0 = snap, the old behaviour)
};