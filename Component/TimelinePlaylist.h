#pragma once
#include <unordered_map>
#include "Component.h"
#include "Timeline.h"

class TimelinePlaylist : public Component
{
public:
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
	void Play(std::string timelineName);
	void AddTimeline(Timeline* timeline, std::string name);
private:
	void BlendTimeline(Timeline* fromTimeline, Timeline* toTimeline);
	std::unordered_map<std::string, Timeline*> m_playlist;
	Timeline* m_current_timeline;
	bool m_skip_update = false;
};