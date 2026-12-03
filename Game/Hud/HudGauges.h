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

// the fight's HUD gauges: hud.json says which actor's stat each one shows, where and in what colour; each gauge is a
// GaugeView listening to StatChanged. The scene only says when the HUD is shown and which body an actor id is.
class HudGauges
{
public:
	bool Load(const std::string& path);
	using FindActor = std::function<GameObject*(const std::string& actorId)>;
	// one view per gauge whose actor is in the fight; an actor without the stat is logged and its gauge left out
	void Build(EventBus& bus, const FindActor& findActor);
	void Clear() { m_views.clear(); }

	using IsInMode = std::function<bool(const GameObject* actor)>; // the rage look's mode colour
	void Draw(ImDrawList* drawList, float screenWidth, float screenHeight, const RageGauge& rageGauge, const IsInMode& isInMode) const;

	size_t ViewCount() const { return m_views.size(); }
	const GaugeView* View(const std::string& gaugeId) const;

private:
	HudLayout m_layout;
	std::vector<std::unique_ptr<GaugeView>> m_views; // file order = draw order
};
