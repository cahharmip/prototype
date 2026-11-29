#include "BodyAura.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include "../../Engine/Core/GameObject.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

using nlohmann::json;

bool BodyAura::Load(const std::string& path)
{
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
	auto number = [&](const json& j, const char* key, float& out, const std::string& where, float minimum)
	{
		auto it = j.find(key);
		if (it == j.end() || !it->is_number()) { problems.push_back(where + ": \"" + key + "\" must be a number"); return; }
		out = it->get<float>();
		if (out < minimum) problems.push_back(where + ": \"" + key + "\" must be >= " + std::to_string(minimum));
	};
	auto text = [&](const json& j, const char* key, std::string& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end() || !it->is_string() || it->get<std::string>().empty()) { problems.push_back(where + ": \"" + key + "\" must be non-empty text"); return; }
		out = it->get<std::string>();
	};
	std::vector<Profile> profiles;
	if (problems.empty())
	{
		if (root.value("version", 0) != 1) problems.push_back("file: \"version\" must be 1");
		auto list = root.find("profiles");
		if (list == root.end() || !list->is_array() || list->empty()) problems.push_back("file: \"profiles\" needs at least one profile");
		else
			for (size_t i = 0; i < list->size(); ++i)
			{
				const json& pj = (*list)[i];
				std::string w = "profiles[" + std::to_string(i) + "]";
				if (!pj.is_object()) { problems.push_back(w + ": must be an object"); continue; }
				Profile p;
				text(pj, "id", p.id, w);
				text(pj, "name", p.name, w);
				text(pj, "effect", p.effect, w);
				w += " (" + p.id + ")";
				number(pj, "height", p.height, w, 0.0f);
				for (const Profile& other : profiles) if (other.id == p.id) problems.push_back(w + ": the id is used twice");
				if (m_vfx != nullptr && !p.effect.empty() && !m_vfx->Has(p.effect))
					problems.push_back(w + ": no VFX effect \"" + p.effect + "\" (Game/Assets/Vfx/" + p.effect + ".vfx.json)");
				auto levels = pj.find("levels");
				if (levels == pj.end() || !levels->is_array() || levels->empty()) { problems.push_back(w + ": \"levels\" needs at least one row (level 1)"); continue; }
				for (size_t l = 0; l < levels->size(); ++l)
				{
					const std::string lw = w + ".levels[" + std::to_string(l) + "]";
					const json& lj = (*levels)[l];
					Level level;
					if (!lj.is_object()) { problems.push_back(lw + ": must be an object"); continue; }
					number(lj, "scale", level.scale, lw, 0.0f);
					number(lj, "brightness", level.brightness, lw, 0.0f);
					number(lj, "rate", level.rate, lw, 0.0f);
					number(lj, "trail", level.trail, lw, 0.01f);
					p.levels.push_back(level);
				}
				profiles.push_back(std::move(p));
			}
	}
	if (!problems.empty())
	{
		std::wstring msg = L"AURA REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) + L" problems, no aura shows):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		m_profiles.clear();
		Reset();
		return false;
	}
	m_profiles = std::move(profiles);
	Reset();
	return true;
}

int BodyAura::Find(const std::string& id) const
{
	for (size_t i = 0; i < m_profiles.size(); ++i) if (m_profiles[i].id == id) return (int)i;
	return -1;
}

void BodyAura::Show(const std::string& profile, GameObject* body, int level)
{
	const int p = Find(profile);
	if (p < 0 || body == nullptr || m_vfx == nullptr) return;
	auto it = std::find_if(m_running.begin(), m_running.end(), [&](const Running& r) { return r.profile == p && r.body == body; });
	if (level <= 0)
	{
		if (it != m_running.end()) { m_vfx->Stop(it->handle); m_running.erase(it); }
		return;
	}
	if (it == m_running.end())
	{
		Running r{ p, body, 0, level };
		r.handle = m_vfx->PlayLooped(m_profiles[p].effect, ContextFor(r)); // its one-shot emitters play at the body
		if (r.handle == 0) return; // the effect is gone (a VFX hot reload): nothing to show
		m_running.push_back(r);
		it = m_running.end() - 1;
	}
	it->level = level;
	m_vfx->SetLoopContext(it->handle, ContextFor(*it));
}

VfxContext BodyAura::ContextFor(const Running& r) const
{
	const Profile& p = m_profiles[r.profile];
	const Level& l = p.levels[std::clamp(r.level, 1, (int)p.levels.size()) - 1];
	const DirectX::XMFLOAT3 pos = r.body->transform->GetPosition();
	const float yaw = DirectX::XMConvertToRadians(r.body->transform->GetRotation().y);
	VfxContext ctx;
	ctx.position = { pos.x, pos.y + p.height, pos.z };
	ctx.direction = { sinf(yaw), 0.0f, cosf(yaw) };
	ctx.scale = l.scale;
	ctx.tint = { l.brightness, l.brightness, l.brightness, 1.0f };
	ctx.rateScale = l.rate;
	ctx.lifeScale = l.trail;
	return ctx;
}

void BodyAura::Update()
{
	for (const Running& r : m_running) m_vfx->SetLoopContext(r.handle, ContextFor(r));
}

void BodyAura::Reset()
{
	if (m_vfx != nullptr) for (const Running& r : m_running) m_vfx->Stop(r.handle);
	m_running.clear();
}
