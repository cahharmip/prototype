#include "HudLayout.h"
#include "../../Engine/Core/JsonStrict.h"
#include <fstream>
#include <sstream>

using nlohmann::json;

namespace
{
	void ReadText(JsonStrict::Strict& strict, const json& object, const char* key, std::string& out, const std::string& where)
	{
		const json* value = strict.Find(object, key, where);
		if (value == nullptr) return;
		if (!value->is_string() || value->get<std::string>().empty()) { strict.problems.push_back(where + "." + key + " must be a name"); return; }
		out = value->get<std::string>();
	}

	void ReadColor(JsonStrict::Strict& strict, const json& object, const char* key, DirectX::XMFLOAT4& out, const std::string& where)
	{
		const json* value = strict.Find(object, key, where);
		if (value == nullptr) return;
		bool isValid = value->is_array() && value->size() == 4;
		if (isValid)
			for (const json& channel : *value) isValid &= channel.is_number() && channel.get<float>() >= 0.0f && channel.get<float>() <= 1.0f;
		if (!isValid) { strict.problems.push_back(where + "." + key + " must be [r, g, b, a], each 0..1"); return; }
		out = { (*value)[0].get<float>(), (*value)[1].get<float>(), (*value)[2].get<float>(), (*value)[3].get<float>() };
	}

	void ReadLength(JsonStrict::Strict& strict, const json& object, const char* key, ScreenLength& out, const std::string& where)
	{
		const json* value = strict.Find(object, key, where);
		if (value == nullptr) return;
		const std::string inside = where + "." + key;
		if (!value->is_object()) { strict.problems.push_back(inside + " must be { \"screen\": share, \"px\": pixels }"); return; }
		strict.Keys(*value, inside, { "screen", "px" });
		strict.Num(*value, "screen", out.screenShare, -1.0f, 1.0f, inside);
		strict.Num(*value, "px", out.pixels, -4096.0f, 4096.0f, inside);
	}
}

bool HudLayout::Load(const std::string& path)
{
	m_isLoaded = false;
	m_gauges.clear();
	std::vector<std::string> problems;
	JsonStrict::Strict strict{ problems };
	json root;
	{
		std::ifstream file(path, std::ios::binary);
		if (!file) problems.push_back("cannot open the file");
		else
		{
			std::stringstream text;
			text << file.rdbuf();
			root = json::parse(text.str(), nullptr, false);
			if (root.is_discarded() || !root.is_object()) problems.push_back("not a valid JSON object");
		}
	}
	if (problems.empty())
	{
		strict.Keys(root, "hud", { "version", "frame", "gauges" });
		if (root.value("version", 0) != 1) problems.push_back("hud.version must be 1");
		if (const json* frame = strict.Find(root, "frame", "hud"))
		{
			strict.Keys(*frame, "hud.frame", { "size", "color" });
			strict.Num(*frame, "size", m_frameSize, 0.0f, 50.0f, "hud.frame");
			ReadColor(strict, *frame, "color", m_frameColor, "hud.frame");
		}
		const json* gauges = strict.Find(root, "gauges", "hud");
		if (gauges != nullptr && !gauges->is_array()) problems.push_back("hud.gauges must be a list");
		else if (gauges != nullptr)
			for (const json& entry : *gauges)
			{
				GaugeDecl gauge;
				const std::string where = "hud.gauges[" + std::to_string(m_gauges.size()) + "]";
				if (!entry.is_object()) { problems.push_back(where + " must be an object"); m_gauges.push_back(gauge); continue; }
				ReadText(strict, entry, "id", gauge.id, where);
				ReadText(strict, entry, "actor", gauge.actor, where);
				ReadText(strict, entry, "stat", gauge.stat, where);
				ReadText(strict, entry, "look", gauge.look, where);
				if (gauge.look == kLookBar)
				{
					strict.Keys(entry, where, { "id", "actor", "stat", "look", "left", "top", "width", "height", "color" });
					ReadLength(strict, entry, "left", gauge.left, where);
					ReadLength(strict, entry, "top", gauge.top, where);
					ReadLength(strict, entry, "width", gauge.width, where);
					strict.Num(entry, "height", gauge.height, 1.0f, 200.0f, where);
					ReadColor(strict, entry, "color", gauge.color, where);
				}
				else if (gauge.look == kLookRage)
				{
					strict.Keys(entry, where, { "id", "actor", "stat", "look", "under" });
					ReadText(strict, entry, "under", gauge.under, where);
					const GaugeDecl* above = Find(gauge.under);
					if (!gauge.under.empty() && (above == nullptr || above->look != kLookBar))
						problems.push_back(where + ".under = \"" + gauge.under + "\" must name a \"bar\" gauge listed before it");
				}
				else if (!gauge.look.empty()) problems.push_back(where + ".look = \"" + gauge.look + "\" must be \"bar\" or \"rage\"");
				if (!gauge.id.empty() && Find(gauge.id) != nullptr) problems.push_back(where + ".id = \"" + gauge.id + "\" is used twice");
				m_gauges.push_back(gauge);
			}
	}
	if (!problems.empty())
	{
		std::wstring message = L"HUD REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) + L" problems, no gauge is drawn):\n";
		for (const std::string& problem : problems) message += L"  - " + Debug::ToWideString(problem.c_str()) + L"\n";
		Debug::Log(message);
		m_gauges.clear();
		return false;
	}
	m_isLoaded = true;
	return true;
}

const GaugeDecl* HudLayout::Find(const std::string& id) const
{
	for (const GaugeDecl& gauge : m_gauges) if (gauge.id == id) return &gauge;
	return nullptr;
}
