#include "EventBus.h"
#include "IEventListener.h"
#include "ListenerRegistry.h"
#include <vector>

EventBus::EventBus() : m_registry(std::make_shared<ListenerRegistry>()) {}

Subscription EventBus::Subscribe(const std::string& eventId, IEventListener* listener)
{
	const int token = m_registry->nextToken++;
	m_registry->entries.push_back({ token, eventId, listener });
	return Subscription(m_registry, token);
}

void EventBus::Publish(const BusEvent& event) const
{
	std::vector<int> tokens;
	for (const ListenerRegistry::Entry& entry : m_registry->entries)
		if (entry.eventId == event.id) tokens.push_back(entry.token);
	for (int token : tokens)
		if (const ListenerRegistry::Entry* entry = m_registry->Find(token)) entry->listener->OnEvent(event);
}

size_t EventBus::GetListenerCount() const
{
	return m_registry->entries.size();
}
