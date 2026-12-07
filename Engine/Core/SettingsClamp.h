#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

namespace SettingsClamp
{
	inline void Clamp(float& v, float lo, float hi) { v = std::isfinite(v) ? std::clamp(v, lo, hi) : lo; }
	inline void Clamp(int& v, int lo, int hi) { v = std::clamp(v, lo, hi); }
	inline void Clamp(DirectX::XMFLOAT3& v, float lo, float hi) { Clamp(v.x, lo, hi); Clamp(v.y, lo, hi); Clamp(v.z, lo, hi); }
}
