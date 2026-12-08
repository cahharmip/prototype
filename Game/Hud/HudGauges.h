#pragma once
#include "GaugeView.h"
#include "HudLayout.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class EventBus;
class GameObject;
class RageGauge;
struct ImDrawList;

class HudGauges
{
public:
	bool Load(const std::string& path);
	using FindActor = std::function<GameObject*(const std::string& actorId)>;
	void Build(EventBus& bus, const FindActor& findActor);
	void Clear() { m_views.clear(); }

	using IsInMode = std::function<bool(const GameObject* actor)>;
	void Draw(ImDrawList* drawList, float screenWidth, float screenHeight, const RageGauge& rageGauge, const IsInMode& isInMode) const;

	size_t GetViewCount() const { return m_views.size(); }
	const GaugeView* View(const std::string& gaugeId) const;

private:
	HudLayout m_layout;
	std::vector<std::unique_ptr<GaugeView>> m_views;
};
