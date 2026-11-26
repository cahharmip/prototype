#pragma once
// R09c clamp helpers for the settings structs' Validate() (look profile, shadow, post, materials, fight tuning).
// Separate from JsonUtil.h so a file that only validates doesn't parse the 25k-line JSON header.
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

namespace SettingsClamp
{
	inline void Clamp(float& v, float lo, float hi) { v = std::isfinite(v) ? std::clamp(v, lo, hi) : lo; } // NaN / inf -> lo
	inline void Clamp(int& v, int lo, int hi) { v = std::clamp(v, lo, hi); }
	inline void Clamp(DirectX::XMFLOAT3& v, float lo, float hi) { Clamp(v.x, lo, hi); Clamp(v.y, lo, hi); Clamp(v.z, lo, hi); }
}
