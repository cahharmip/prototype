#pragma once

struct BusEvent;

class IEventListener
{
public:
	virtual ~IEventListener() = default;
	virtual void OnEvent(const BusEvent& event) = 0;
};
