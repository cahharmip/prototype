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
	void AddTimeline(Timeline* timeline, std::string name);
	void Freeze(int frame);

	bool IsCurrentFinished() const { return m_current_timeline != nullptr && m_current_timeline->IsFinished(); }
private:
	void BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline);
	std::unordered_map<std::string, Timeline*> m_playlist;
	Timeline* m_current_timeline = nullptr;
	bool m_isFreezing = true;
	int m_freeze_counter = -1;
};