#include "Subscription.h"
#include "ListenerRegistry.h"

Subscription::Subscription(Subscription&& other) noexcept
	: m_registry(std::move(other.m_registry)), m_token(other.m_token)
{
	other.m_token = 0;
}

Subscription& Subscription::operator=(Subscription&& other) noexcept
{
	if (this == &other) return *this;
	Cancel();
	m_registry = std::move(other.m_registry);
	m_token = other.m_token;
	other.m_token = 0;
	return *this;
}

void Subscription::Cancel()
{
	if (std::shared_ptr<ListenerRegistry> registry = m_registry.lock()) registry->Remove(m_token);
	m_registry.reset();
	m_token = 0;
}

bool Subscription::IsActive() const
{
	std::shared_ptr<ListenerRegistry> registry = m_registry.lock();
	return registry != nullptr && registry->Find(m_token) != nullptr;
}
