#pragma once
#include <memory>
#include <utility>

struct ListenerRegistry;

class Subscription
{
public:
	Subscription() = default;
	Subscription(std::weak_ptr<ListenerRegistry> registry, int token) : m_registry(std::move(registry)), m_token(token) {}
	~Subscription() { Cancel(); }
	Subscription(const Subscription&) = delete;
	Subscription& operator=(const Subscription&) = delete;
	Subscription(Subscription&& other) noexcept;
	Subscription& operator=(Subscription&& other) noexcept;

	void Cancel();
	bool IsActive() const;

private:
	std::weak_ptr<ListenerRegistry> m_registry;
	int m_token = 0;
};
