#include "RageGauge.h"
#include "../Data/DataFile.h"
#include "../Data/DataReader.h"
#include "../Data/ISectionReader.h"
#include "../../Engine/pch.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <cmath>

namespace
{
	constexpr int kRageGaugeVersion = 1;

	class RageGaugeReader : public ISectionReader
	{
	public:
		RageGaugeReader(RageGauge& gauge, float& pulseHz, DirectX::XMFLOAT4& fill, DirectX::XMFLOAT4& full, DirectX::XMFLOAT4& pulse, DirectX::XMFLOAT4& mode)
			: m_gauge(gauge), m_pulseHz(pulseHz), m_fill(fill), m_full(full), m_pulse(pulse), m_mode(mode) {}
		void Read(DataReader& file) override
		{
			file.Number("gap", m_gauge.gap, 0.0f, 100.0f);
			file.Number("height", m_gauge.height, 1.0f, 100.0f);
			file.Number("glowSize", m_gauge.glowSize, 0.0f, 50.0f);
			file.Number("pulseHz", m_pulseHz, 0.0f, 20.0f);
			file.Color("fillColor", m_fill);
			file.Color("fullColor", m_full);
			file.Color("pulseColor", m_pulse);
			file.Color("modeColor", m_mode);
			file.Color("glowColor", m_gauge.glowColor);
		}

	private:
		RageGauge& m_gauge;
		float& m_pulseHz;
		DirectX::XMFLOAT4& m_fill;
		DirectX::XMFLOAT4& m_full;
		DirectX::XMFLOAT4& m_pulse;
		DirectX::XMFLOAT4& m_mode;
	};
}

bool RageGauge::Load(const std::string& path)
{
	RageGaugeReader reader(*this, m_pulseHz, m_fill, m_full, m_pulse, m_mode);
	DataFile file("rage gauge", kRageGaugeVersion);
	file.SetRootReader(&reader);
	m_loaded = file.Load(path);
	return m_loaded;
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
