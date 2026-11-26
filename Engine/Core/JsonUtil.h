#pragma once
// R09 the few JSON helpers every settings file uses (look profiles, material files, the fight tuning), in one
// place. Include only from .cpp files: it pulls in the full 25k-line nlohmann/json header.
#include "../Library/nlohmann/json.hpp"
#include <DirectXMath.h>
#include <cmath>

namespace JsonUtil
{
	using nlohmann::json;

	// floats are written rounded to 4 decimals: 0.7f -> 0.7 in the file, not 0.699999988079071
	inline double Round(float v) { return std::round((double)v * 10000.0) / 10000.0; }
	inline json Num(float v) { return Round(v); }
	inline json Vec3(const DirectX::XMFLOAT3& v) { return json::array({ Round(v.x), Round(v.y), Round(v.z) }); }

	// read a key if it is there; otherwise the value keeps what it had (the code default): a file only has to
	// list what differs, and an older file still loads after a new setting is added
	inline void Get(const json& j, const char* key, DirectX::XMFLOAT3& v)
	{
		auto it = j.find(key);
		if (it != j.end() && it->is_array() && it->size() == 3) v = { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>() };
	}
	template <typename T> void Get(const json& j, const char* key, T& v)
	{
		auto it = j.find(key);
		if (it != j.end() && !it->is_null()) v = it->get<T>();
	}
	inline const json& Section(const json& j, const char* key)
	{
		static const json empty = json::object();
		auto it = j.find(key);
		return (it != j.end() && it->is_object()) ? *it : empty;
	}
	// every float in a finished document, rounded (one pass instead of wrapping each value)
	inline void RoundAll(json& j)
	{
		if (j.is_number_float()) j = std::round(j.get<double>() * 10000.0) / 10000.0;
		else if (j.is_structured()) for (json& child : j) RoundAll(child);
	}
}
