#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

// a length on screen: a share of the screen's size plus pixels (left 0.2 = a fifth in; top 1.0 / -60 = 60 px above the bottom)
struct ScreenLength
{
	float screenShare = 0.0f;
	float pixels = 0.0f;
	float At(float screenSize) const { return screenSize * screenShare + pixels; }
};

struct GaugeDecl
{
	std::string id;
	std::string actor;
	std::string stat;
	std::string look;  // "bar": placed and coloured here; "rage": the rage gauge's own look, under another gauge
	ScreenLength left;
	ScreenLength top;
	ScreenLength width;
	float height = 0.0f;
	DirectX::XMFLOAT4 color{};
	std::string under; // look "rage": the "bar" gauge it sits under (its left and width)
};

class HudLayout
{
public:
	static constexpr const char* kLookBar = "bar";
	static constexpr const char* kLookRage = "rage";

	// false = the file could not be read (logged): no gauge is drawn. Warnings are logged and the rest is used
	bool Load(const std::string& path);
	bool IsLoaded() const { return m_isLoaded; }
	const std::vector<GaugeDecl>& Gauges() const { return m_gauges; }
	const GaugeDecl* Find(const std::string& id) const;
	float FrameSize() const { return m_frameSize; }
	const DirectX::XMFLOAT4& FrameColor() const { return m_frameColor; }

private:
	bool m_isLoaded = false;
	float m_frameSize = 0.0f;
	DirectX::XMFLOAT4 m_frameColor{};
	std::vector<GaugeDecl> m_gauges;
};
