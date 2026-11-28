#pragma once
#include <DirectXMath.h>
#include <string>

// The rage gauge's look (S12, D-61): how the HUD bar under the player's HP shows the meter. It is drawn with
// DemoScene::DrawHud's own bar helper; this only decides where, how tall and in what colour. Data:
// Game/Assets/Tuning/rage_gauge.json (refused with every problem listed, then the gauge is not drawn).
//   filling   fillColor
//   full      fullColor <-> pulseColor at pulseHz (real time), and a glow round the bar: "press now"
//   the mode  modeColor while the meter drains (it IS the mode's time left, see StatusResolver::DrainMeters)
class RageGauge
{
public:
	bool Load(const std::string& path);
	bool IsLoaded() const { return m_loaded; }
	void Update(float realDeltaTime) { m_time += realDeltaTime; } // the pulse runs on real time (a slow-mo never stalls it)

	struct Look
	{
		DirectX::XMFLOAT4 fill{};  // the bar's colour now, 0..1 RGBA
		float glow = 0.0f;         // 0..1 alpha of the glow round the bar (full only)
	};
	Look LookFor(float ratio, bool inMode) const;

	float gap = 0.0f;       // px between the HP bar and the gauge
	float height = 0.0f;    // px
	float glowSize = 0.0f;  // px the glow reaches outside the bar
	DirectX::XMFLOAT4 glowColor{};

private:
	bool m_loaded = false;
	float m_time = 0.0f;
	float m_pulseHz = 0.0f;
	DirectX::XMFLOAT4 m_fill{}, m_full{}, m_pulse{}, m_mode{};
};
