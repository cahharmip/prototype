#pragma once
#include "../Events/IEventListener.h"
#include "../Events/Subscription.h"
#include "HudLayout.h"

class EventBus;
class GameObject;

class GaugeView : public IEventListener
{
public:
	GaugeView(const GaugeDecl& decl, const GameObject* actor, float value, float max, EventBus& bus);
	GaugeView(const GaugeView&) = delete;
	GaugeView& operator=(const GaugeView&) = delete;

	void OnEvent(const BusEvent& event) override;

	const GaugeDecl& GetDecl() const { return m_decl; }
	const GameObject* GetActor() const { return m_actor; }
	bool HasMax() const { return m_max > 0.0f; }
	float GetRatio() const { return HasMax() ? m_value / m_max : 1.0f; }

private:
	GaugeDecl m_decl;
	const GameObject* m_actor = nullptr;
	float m_value = 0.0f;
	float m_max = 0.0f;
	Subscription m_subscription;
};
