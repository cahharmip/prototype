#pragma once
#include <string>
#include <variant>

class GameObject;

struct StatChanged
{
	static constexpr const char* kId = "StatChanged";
	const GameObject* actor = nullptr;
	std::string stat;
	float value = 0.0f;
	float max = 0.0f;
};

struct BusEvent
{
	std::string id;
	std::variant<StatChanged> data;

	static BusEvent Of(const StatChanged& statChanged) { return BusEvent{ StatChanged::kId, statChanged }; }
};
