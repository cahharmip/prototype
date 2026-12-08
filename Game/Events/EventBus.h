#pragma once
#include "BusEvent.h"
#include "Subscription.h"
#include <memory>
#include <string>

class IEventListener;
struct ListenerRegistry;

class EventBus
{
public:
	EventBus();
	EventBus(const EventBus&) = delete;
	EventBus& operator=(const EventBus&) = delete;

	[[nodiscard]] Subscription Subscribe(const std::string& eventId, IEventListener* listener);
	void Publish(const BusEvent& event) const;
	size_t GetListenerCount() const;

private:
	std::shared_ptr<ListenerRegistry> m_registry;
};
