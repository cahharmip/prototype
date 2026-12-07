#pragma once
#include <DirectXMath.h>
#include <functional>
#include <string>

struct ImDrawList;

class RageGauge
{
public:
	bool Load(const std::string& path);
	bool IsLoaded() const { return m_loaded; }
	void Update(float realDeltaTime) { m_time += realDeltaTime; }

	using BarFn = std::function<void(float, float, float, float, float, unsigned int)>;
	void Draw(ImDrawList* dl, const BarFn& bar, float x, float top, float width, float ratio, bool inMode) const;

	struct Look
	{
		DirectX::XMFLOAT4 fill{};
		float glow = 0.0f;
	};
	Look LookFor(float ratio, bool inMode) const;

	float gap = 0.0f;
	float height = 0.0f;
	float glowSize = 0.0f;
	DirectX::XMFLOAT4 glowColor{};

private:
	bool m_loaded = false;
	float m_time = 0.0f;
	float m_pulseHz = 0.0f;
	DirectX::XMFLOAT4 m_fill{}, m_full{}, m_pulse{}, m_mode{};
};
