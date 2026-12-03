#include "HudLayout.h"
#include "../Data/DataFile.h"
#include "../Data/DataReader.h"
#include "../Data/ISectionReader.h"

namespace
{
	constexpr int kHudVersion = 1;

	void ReadLength(DataReader& gauge, const char* key, ScreenLength& out)
	{
		DataReader length = gauge.Child(key);
		length.Number("screen", out.screenShare, -1.0f, 1.0f);
		length.Number("px", out.pixels, -4096.0f, 4096.0f);
	}

	class FrameReader : public ISectionReader
	{
	public:
		FrameReader(float& size, DirectX::XMFLOAT4& color) : m_size(size), m_color(color) {}
		void Read(DataReader& section) override
		{
			section.Number("size", m_size, 0.0f, 50.0f);
			section.Color("color", m_color);
		}

	private:
		float& m_size;
		DirectX::XMFLOAT4& m_color;
	};

	// a gauge that can't be placed (no id, an unknown look, "under" naming no bar before it) is left out with a
	// warning; the others are still drawn
	class GaugesReader : public ISectionReader
	{
	public:
		GaugesReader(HudLayout& layout, std::vector<GaugeDecl>& gauges) : m_layout(layout), m_gauges(gauges) {}
		void Read(DataReader& section) override
		{
			for (DataReader& entry : section.Items())
			{
				if (!entry.IsObject()) { entry.Problems().Warn(entry.Where() + " is not an object: left out"); continue; }
				GaugeDecl gauge;
				entry.Text("id", gauge.id);
				entry.Text("actor", gauge.actor);
				entry.Text("stat", gauge.stat);
				entry.Text("look", gauge.look);
				if (gauge.look == HudLayout::kLookBar)
				{
					ReadLength(entry, "left", gauge.left);
					ReadLength(entry, "top", gauge.top);
					ReadLength(entry, "width", gauge.width);
					entry.Number("height", gauge.height, 1.0f, 200.0f);
					entry.Color("color", gauge.color);
				}
				else if (gauge.look == HudLayout::kLookRage)
				{
					entry.Text("under", gauge.under);
				}
				const std::string problem = ProblemWith(gauge);
				if (!problem.empty()) { entry.Problems().Warn(entry.Where() + ": " + problem + ": left out"); continue; }
				m_gauges.push_back(gauge);
			}
		}

	private:
		std::string ProblemWith(const GaugeDecl& gauge) const
		{
			if (gauge.id.empty() || gauge.actor.empty() || gauge.stat.empty()) return "\"id\", \"actor\" and \"stat\" are needed";
			if (m_layout.Find(gauge.id) != nullptr) return "the id \"" + gauge.id + "\" is used twice";
			if (gauge.look != HudLayout::kLookBar && gauge.look != HudLayout::kLookRage) return "\"look\" = \"" + gauge.look + "\" must be \"bar\" or \"rage\"";
			if (gauge.look == HudLayout::kLookRage)
			{
				const GaugeDecl* above = m_layout.Find(gauge.under);
				if (above == nullptr || above->look != HudLayout::kLookBar) return "\"under\" = \"" + gauge.under + "\" must name a \"bar\" gauge listed before it";
			}
			return {};
		}

		HudLayout& m_layout;
		std::vector<GaugeDecl>& m_gauges;
	};
}

bool HudLayout::Load(const std::string& path)
{
	m_gauges.clear();
	FrameReader frameReader(m_frameSize, m_frameColor);
	GaugesReader gaugesReader(*this, m_gauges);
	DataFile file("hud", kHudVersion);
	file.AddSection("frame", &frameReader);
	file.AddSection("gauges", &gaugesReader);
	m_isLoaded = file.Load(path);
	if (!m_isLoaded) m_gauges.clear();
	return m_isLoaded;
}

const GaugeDecl* HudLayout::Find(const std::string& id) const
{
	for (const GaugeDecl& gauge : m_gauges) if (gauge.id == id) return &gauge;
	return nullptr;
}
