#include "GaugeView.h"
#include "../Events/BusEvent.h"
#include "../Events/EventBus.h"

GaugeView::GaugeView(const GaugeDecl& decl, const GameObject* actor, float value, float max, EventBus& bus)
	: m_decl(decl), m_actor(actor), m_value(value), m_max(max)
{
	m_subscription = bus.Subscribe(StatChanged::kId, this);
}

void GaugeView::OnEvent(const BusEvent& event)
{
	const StatChanged* changed = std::get_if<StatChanged>(&event.data);
	if (changed == nullptr || changed->actor != m_actor || changed->stat != m_decl.stat) return;
	m_value = changed->value;
	m_max = changed->max;
}
