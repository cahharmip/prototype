#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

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
	std::string look;
	ScreenLength left;
	ScreenLength top;
	ScreenLength width;
	float height = 0.0f;
	DirectX::XMFLOAT4 color{};
	std::string under;
};

class HudLayout
{
public:
	static constexpr const char* kLookBar = "bar";
	static constexpr const char* kLookRage = "rage";

	bool Load(const std::string& path);
	bool IsLoaded() const { return m_isLoaded; }
	const std::vector<GaugeDecl>& GetGauges() const { return m_gauges; }
	const GaugeDecl* Find(const std::string& id) const;
	float GetFrameSize() const { return m_frameSize; }
	const DirectX::XMFLOAT4& GetFrameColor() const { return m_frameColor; }

private:
	bool m_isLoaded = false;
	float m_frameSize = 0.0f;
	DirectX::XMFLOAT4 m_frameColor{};
	std::vector<GaugeDecl> m_gauges;
};
