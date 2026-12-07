#pragma once
#include "../Library/nlohmann/json.hpp"
#include "../pch.h"
#include "SettingsClamp.h"
#include <DirectXMath.h>
#include <cmath>
#include <algorithm>
#include <type_traits>
#include <limits>

namespace JsonUtil
{
	using nlohmann::json;

	inline double Round(float v) { return std::round((double)v * 10000.0) / 10000.0; }
	inline json Vec3(const DirectX::XMFLOAT3& v) { return json::array({ Round(v.x), Round(v.y), Round(v.z) }); }

	inline void WrongType(const char* key, const char* expected)
	{
		std::string k(key);
		Debug::Log(L"JSON: \"" + std::wstring(k.begin(), k.end()) + L"\" is not " + std::wstring(expected, expected + strlen(expected)) +
			L": the default is kept\n");
	}

	inline void Get(const json& j, const char* key, DirectX::XMFLOAT3& v)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		if (!it->is_array() || it->size() != 3 || !(*it)[0].is_number() || !(*it)[1].is_number() || !(*it)[2].is_number())
		{
			WrongType(key, "3 numbers");
			return;
		}
		v = { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>() };
	}
	template <typename T> void Get(const json& j, const char* key, T& v)
	{
		auto it = j.find(key);
		if (it == j.end() || it->is_null()) return;
		static_assert(std::is_same_v<T, bool> || std::is_same_v<T, int> || std::is_same_v<T, float> || std::is_same_v<T, std::string>,
			"JsonUtil::Get reads bool / int / float / string (enums: read an int, then clamp)");
		if constexpr (std::is_same_v<T, bool>)
		{
			if (!it->is_boolean()) { WrongType(key, "true / false"); return; }
			v = it->get<bool>();
		}
		else if constexpr (std::is_same_v<T, std::string>)
		{
			if (!it->is_string()) { WrongType(key, "text"); return; }
			v = it->get<std::string>();
		}
		else
		{
			if (!it->is_number()) { WrongType(key, "a number"); return; }
			const double d = it->get<double>();
			if (!std::isfinite(d) || d < (double)std::numeric_limits<T>::lowest() || d > (double)(std::numeric_limits<T>::max)())
			{
				WrongType(key, "a number in range");
				return;
			}
			if constexpr (std::is_same_v<T, int>)
			{
				if (d != std::floor(d)) { WrongType(key, "a whole number"); return; }
			}
			v = (T)d;
		}
	}
	inline const json& Section(const json& j, const char* key)
	{
		static const json empty = json::object();
		auto it = j.find(key);
		return (it != j.end() && it->is_object()) ? *it : empty;
	}
	inline void RoundAll(json& j)
	{
		if (j.is_number_float()) j = std::round(j.get<double>() * 10000.0) / 10000.0;
		else if (j.is_structured()) for (json& child : j) RoundAll(child);
	}
	using SettingsClamp::Clamp;
}
