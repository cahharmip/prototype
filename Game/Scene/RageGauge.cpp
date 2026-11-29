#include "RageGauge.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include "../../Engine/pch.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <cmath>
#include <fstream>
#include <sstream>
#include <vector>

using nlohmann::json;

bool RageGauge::Load(const std::string& path)
{
	m_loaded = false;
	std::vector<std::string> problems;
	json root;
	{
		std::ifstream f(path, std::ios::binary);
		if (!f) problems.push_back("cannot open the file");
		else
		{
			std::stringstream ss;
			ss << f.rdbuf();
			root = json::parse(ss.str(), nullptr, false);
			if (root.is_discarded() || !root.is_object()) problems.push_back("not a valid JSON object");
		}
	}
	auto number = [&](const char* key, float& out, float lo, float hi)
	{
		auto it = root.find(key);
		if (it == root.end() || !it->is_number()) { problems.push_back(std::string("\"") + key + "\" must be a number"); return; }
		out = it->get<float>();
		if (out < lo || out > hi) problems.push_back(std::string("\"") + key + "\" must be in " + std::to_string(lo) + " .. " + std::to_string(hi));
	};
	auto color = [&](const char* key, DirectX::XMFLOAT4& out)
	{
		auto it = root.find(key);
		bool ok = it != root.end() && it->is_array() && it->size() == 4;
		if (ok) for (const json& c : *it) ok &= c.is_number() && c.get<float>() >= 0.0f && c.get<float>() <= 1.0f;
		if (!ok) { problems.push_back(std::string("\"") + key + "\" must be [r, g, b, a], each 0..1"); return; }
		out = { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>(), (*it)[3].get<float>() };
	};
	if (problems.empty())
	{
		if (root.value("version", 0) != 1) problems.push_back("\"version\" must be 1");
		number("gap", gap, 0.0f, 100.0f);
		number("height", height, 1.0f, 100.0f);
		number("glowSize", glowSize, 0.0f, 50.0f);
		number("pulseHz", m_pulseHz, 0.0f, 20.0f);
		color("fillColor", m_fill);
		color("fullColor", m_full);
		color("pulseColor", m_pulse);
		color("modeColor", m_mode);
		color("glowColor", glowColor);
	}
	if (!problems.empty())
	{
		std::wstring msg = L"RAGE GAUGE REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) + L" problems, the gauge is not drawn):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	m_loaded = true;
	return true;
}

RageGauge::Look RageGauge::LookFor(float ratio, bool inMode) const
{
	Look look;
	if (inMode) { look.fill = m_mode; return look; }
	if (ratio < 1.0f) { look.fill = m_fill; return look; }
	const float k = 0.5f + 0.5f * sinf(m_time * m_pulseHz * DirectX::XM_2PI); // 0..1, once per 1 / pulseHz s
	auto mix = [k](float a, float b) { return a + (b - a) * k; };
	look.fill = { mix(m_full.x, m_pulse.x), mix(m_full.y, m_pulse.y), mix(m_full.z, m_pulse.z), mix(m_full.w, m_pulse.w) };
	look.glow = k;
	return look;
}

void RageGauge::Draw(ImDrawList* dl, const BarFn& bar, float x, float top, float width, float ratio, bool inMode) const
{
	if (!m_loaded || dl == nullptr) return;
	const Look look = LookFor(ratio, inMode);
	auto col = [](const DirectX::XMFLOAT4& c, float alpha) { return IM_COL32((int)(c.x * 255), (int)(c.y * 255), (int)(c.z * 255), (int)(c.w * alpha * 255)); };
	const float y = top + gap, g = glowSize;
	if (look.glow > 0.0f) // full: a glow round the bar, "press now"
		dl->AddRectFilled(ImVec2(x - g, y - g), ImVec2(x + width + g, y + height + g), col(glowColor, look.glow), g);
	bar(x, y, width, height, ratio, col(look.fill, 1.0f));
}
