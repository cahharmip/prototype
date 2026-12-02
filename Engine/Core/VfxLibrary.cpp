#include "VfxLibrary.h"
#include "GameObject.h"
#include "JsonUtil.h"
#include "GameTime.h"
#include "../Library/imgui/imgui.h"
#include <fstream>
#include <algorithm>
#include <cmath>

using nlohmann::json;
using namespace DirectX;

namespace
{
	std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

	void GetRange(const json& j, const char* key, float& lo, float& hi)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		if (it->is_number()) { lo = hi = it->get<float>(); return; }
		if (it->is_array() && it->size() == 2 && (*it)[0].is_number() && (*it)[1].is_number()) { lo = (*it)[0].get<float>(); hi = (*it)[1].get<float>(); return; }
		JsonUtil::WrongType(key, "a number or [min, max]");
	}
	// [[t, v], ...] up to 4 keys
	void GetCurve(const json& j, const char* key, LifeCurve& curve)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		if (it->is_number()) { curve.count = 1; curve.v[0] = it->get<float>(); return; }
		if (!it->is_array() || it->empty()) { JsonUtil::WrongType(key, "[[t, value], ...]"); return; }
		LifeCurve read;
		int n = 0;
		for (const json& k : *it)
		{
			if (n == 4) { JsonUtil::WrongType(key, "at most 4 keys (the rest are ignored)"); break; }
			if (!k.is_array() || k.size() != 2 || !k[0].is_number() || !k[1].is_number()) { JsonUtil::WrongType(key, "[[t, value], ...]"); return; }
			read.t[n] = std::clamp(k[0].get<float>(), 0.0f, 1.0f); read.v[n] = k[1].get<float>(); ++n;
		}
		if (n == 0) return;
		read.count = n;
		// keys in time order, whatever order they were typed in
		for (int a = 1; a < n; ++a)
			for (int b = a; b > 0 && read.t[b] < read.t[b - 1]; --b) { std::swap(read.t[b], read.t[b - 1]); std::swap(read.v[b], read.v[b - 1]); }
		curve = read; // a half-written curve never replaces the default
	}
	bool GetColor4(const json& c, XMFLOAT4& out)
	{
		if (!c.is_array() || (c.size() != 3 && c.size() != 4)) return false;
		for (const json& x : c) if (!x.is_number()) return false;
		out = { c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c.size() == 4 ? c[3].get<float>() : 1.0f };
		return true;
	}
	// [r, g, b(, a)] or [[t, [r, g, b, a]], ...]
	void GetColorCurve(const json& j, const char* key, ColorCurve& curve)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		XMFLOAT4 single;
		if (GetColor4(*it, single)) { curve.count = 1; curve.v[0] = single; return; }
		if (!it->is_array()) { JsonUtil::WrongType(key, "a colour or [[t, colour], ...]"); return; }
		int n = 0;
		for (const json& k : *it)
		{
			if (n == 4) break;
			if (!k.is_array() || k.size() != 2 || !k[0].is_number() || !GetColor4(k[1], curve.v[n])) { JsonUtil::WrongType(key, "[[t, colour], ...]"); return; }
			curve.t[n] = k[0].get<float>(); ++n;
		}
		curve.count = n;
	}
	template <class E> void GetEnum(const json& j, const char* key, E& out, std::initializer_list<std::pair<const char*, E>> names)
	{
		std::string s;
		JsonUtil::Get(j, key, s);
		if (s.empty()) return;
		for (auto& [name, value] : names) if (s == name) { out = value; return; }
		JsonUtil::WrongType(key, "one of the listed names");
	}
	XMVECTOR Perpendicular(FXMVECTOR n)
	{
		XMVECTOR helper = fabsf(XMVectorGetY(n)) > 0.9f ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
		return XMVector3Normalize(XMVector3Cross(n, helper));
	}
}

bool VfxLibrary::Init(ID3D11Device* device, ParticleSystem* particles, const std::string& folder)
{
	m_device = device;
	m_particles = particles;
	m_folder = folder;
	return Reload();
}

bool VfxLibrary::Reload()
{
	if (m_particles == nullptr) return false;
	// everything that pointed at the old looks goes: textured particles, delayed spawns (loops re-resolve by name)
	m_particles->ResetLooks();
	m_particles->ResetSheets();
	m_sheetIndex.clear();
	m_effects.clear();
	m_pending.clear();
	m_stamps.clear();
	m_particles->LoadAtlas(m_device, m_folder + "vfx_atlas.png"); // a re-generated sheet comes in with its description
	bool ok = LoadAtlas(m_folder + "vfx_atlas.json");
	LoadSettings(m_folder + "vfx_settings.json");
	int loaded = 0;
	std::error_code ec;
	for (const auto& entry : std::filesystem::directory_iterator(m_folder, ec))
	{
		const std::string name = entry.path().filename().string();
		if (name.size() > 9 && name.substr(name.size() - 9) == ".vfx.json")
		{
			if (LoadEffect(entry.path())) ++loaded; else ok = false;
		}
	}
	for (const auto& entry : std::filesystem::directory_iterator(m_folder, ec))
		m_stamps[entry.path().string()] = std::filesystem::last_write_time(entry.path(), ec);
	m_status = std::to_string(loaded) + " effects loaded" + (ok ? "" : " (some failed: see the log)");
	Debug::Log(L"VFX: " + Wide(m_status) + L"\n");
	return ok;
}

bool VfxLibrary::LoadAtlas(const std::string& jsonPath)
{
	std::ifstream in(jsonPath);
	if (!in) { Debug::Log(L"VFX: no atlas description " + Wide(jsonPath) + L"\n"); return false; }
	json j = json::parse(in, nullptr, false);
	if (j.is_discarded() || !j.is_object()) { Debug::Log(L"VFX: broken atlas description\n"); return false; }
	float size = 2048.0f;
	JsonUtil::Get(j, "size", size);
	const json& sheets = JsonUtil::Section(j, "sheets");
	for (auto it = sheets.begin(); it != sheets.end(); ++it)
	{
		const json& s = it.value();
		int x = 0, y = 0, w = 0, h = 0, cols = 1, rows = 1, frames = 1;
		bool loop = false;
		JsonUtil::Get(s, "x", x); JsonUtil::Get(s, "y", y); JsonUtil::Get(s, "w", w); JsonUtil::Get(s, "h", h);
		JsonUtil::Get(s, "cols", cols); JsonUtil::Get(s, "rows", rows); JsonUtil::Get(s, "frames", frames); JsonUtil::Get(s, "loop", loop);
		if (cols < 1 || rows < 1 || w <= 0 || h <= 0) continue;
		SheetRegion r;
		r.u0 = x / size; r.v0 = y / size;
		r.du = (float)w / cols / size; r.dv = (float)h / rows / size;
		r.cols = cols; r.frames = std::clamp(frames, 1, cols * rows); r.loop = loop;
		m_sheetIndex[it.key()] = m_particles->AddSheet(r);
	}
	return true;
}

// budgets as data: how many big quads (fill rate) and from what size (no file = the code defaults)
bool VfxLibrary::LoadSettings(const std::string& path)
{
	std::ifstream in(path);
	// a key (or the file) taken away on a hot reload goes back to the default, not to the last value
	m_particles->bigBudget = ParticleSystem::kDefaultBigBudget;
	m_particles->bigSize = ParticleSystem::kDefaultBigSize;
	if (!in) return false;
	json j = json::parse(in, nullptr, false);
	if (j.is_discarded() || !j.is_object()) { Debug::Log(L"VFX: broken vfx_settings.json: defaults used\n"); return false; }
	JsonUtil::Get(j, "bigBudget", m_particles->bigBudget);
	JsonUtil::Get(j, "bigSize", m_particles->bigSize);
	SettingsClamp::Clamp(m_particles->bigBudget, 0, ParticleSystem::kMaxParticles);
	SettingsClamp::Clamp(m_particles->bigSize, 0.05f, 20.0f);
	return true;
}

bool VfxLibrary::LoadEffect(const std::filesystem::path& file)
{
	std::ifstream in(file);
	json j = json::parse(in, nullptr, false);
	const std::string name = file.filename().string().substr(0, file.filename().string().size() - 9);
	if (j.is_discarded() || !j.is_object() || !j.contains("emitters") || !j["emitters"].is_array())
	{
		Debug::Log(L"VFX: " + Wide(name) + L": not an effect file (needs \"emitters\": [...]): skipped\n");
		return false;
	}
	Effect effect;
	for (const json& e : j["emitters"])
	{
		if (!e.is_object()) continue;
		ParticleLook look;
		std::string sheet;
		JsonUtil::Get(e, "sheet", sheet);
		auto found = m_sheetIndex.find(sheet);
		look.sheet = found != m_sheetIndex.end() ? found->second : -1;
		if (look.sheet < 0) Debug::Log(L"VFX: " + Wide(name) + L": unknown sheet \"" + Wide(sheet) + L"\": that emitter is off\n");
		GetEnum(e, "quad", look.quad, { { "billboard", ParticleLook::Quad::Billboard }, { "velocity", ParticleLook::Quad::Velocity },
			{ "axis", ParticleLook::Quad::Axis }, { "plane", ParticleLook::Quad::Plane } });
		GetEnum(e, "clock", look.clock, { { "world", ParticleLook::Clock::World }, { "real", ParticleLook::Clock::Real } });
		JsonUtil::Get(e, "additive", look.additive);
		JsonUtil::Get(e, "emissive", look.emissive);
		JsonUtil::Get(e, "soft", look.softDistance);
		JsonUtil::Get(e, "nearFade", look.nearFade);
		JsonUtil::Get(e, "aspect", look.aspect);
		JsonUtil::Get(e, "velocityStretch", look.velocityStretch);
		JsonUtil::Get(e, "cameraOffset", look.cameraOffset);
		JsonUtil::Get(e, "pivot", look.pivot);
		JsonUtil::Get(e, "fps", look.fps);
		JsonUtil::Get(e, "frameBlend", look.frameBlend);
		JsonUtil::Get(e, "randomFrame", look.randomStartFrame);
		JsonUtil::Get(e, "keepColor", look.keepColor);
		GetCurve(e, "sizeOverLife", look.size);
		for (int k = 0; k < look.size.count; ++k) look.size.v[k] = (std::max)(look.size.v[k], 0.0f);
		GetCurve(e, "alphaOverLife", look.alpha);
		GetColorCurve(e, "color", look.color);
		using SettingsClamp::Clamp;
		Clamp(look.additive, 0.0f, 1.0f); Clamp(look.emissive, 0.0f, 50.0f); Clamp(look.softDistance, 0.0f, 5.0f);
		Clamp(look.nearFade, 0.0f, 5.0f); Clamp(look.aspect, 0.05f, 20.0f); Clamp(look.fps, 0.0f, 120.0f);
		Clamp(look.velocityStretch, 0.0f, 1.0f); Clamp(look.cameraOffset, 0.0f, 10.0f); Clamp(look.pivot, -1.0f, 1.0f);

		Emitter em;
		em.look = m_particles->AddLook(look);
		JsonUtil::Get(e, "count", em.count);
		JsonUtil::Get(e, "rate", em.rate);
		JsonUtil::Get(e, "delay", em.delayFrames);
		GetRange(e, "life", em.life.min, em.life.max);
		GetRange(e, "size", em.size.min, em.size.max);
		GetRange(e, "speed", em.speed.min, em.speed.max);
		GetRange(e, "rotation", em.rotation.min, em.rotation.max);
		GetRange(e, "spin", em.spin.min, em.spin.max);
		GetEnum(e, "shape", em.shape, { { "point", Emitter::Shape::Point }, { "sphere", Emitter::Shape::Sphere },
			{ "disc", Emitter::Shape::Disc }, { "ring", Emitter::Shape::Ring } });
		JsonUtil::Get(e, "radius", em.radius);
		GetEnum(e, "velocity", em.velocity, { { "cone", Emitter::Velocity::Cone }, { "radial", Emitter::Velocity::Radial }, { "none", Emitter::Velocity::None } });
		GetEnum(e, "basis", em.velocityBasis, { { "dir", Emitter::Basis::Dir }, { "up", Emitter::Basis::Up } });
		std::string axis;
		JsonUtil::Get(e, "axis", axis);
		em.axisAlongVelocity = axis == "velocity";
		if (axis == "up") em.axis = Emitter::Basis::Up;
		JsonUtil::Get(e, "spread", em.spreadDeg);
		JsonUtil::Get(e, "gravity", em.gravity);
		JsonUtil::Get(e, "drag", em.drag);
		JsonUtil::Get(e, "offsetAlong", em.offsetAlong);
		JsonUtil::Get(e, "offsetUp", em.offsetUp);
		em.count = std::clamp(em.count, 0, 256);
		if (look.sheet < 0) { em.count = 0; em.rate = 0.0f; } // nothing to draw it with: spawns nothing (no budget spent)
		em.delayFrames = std::clamp(em.delayFrames, 0, 600);
		em.rate = std::clamp(em.rate, 0.0f, 500.0f);
		effect.emitters.push_back(em);
	}
	m_effects[name] = std::move(effect);
	return true;
}

void VfxLibrary::Play(const std::string& name, const VfxContext& ctx)
{
	auto it = m_effects.find(name);
	if (it == m_effects.end()) return; // a missing effect is silent in play (the F1 list shows what exists)
	for (size_t i = 0; i < it->second.emitters.size(); ++i)
	{
		const Emitter& e = it->second.emitters[i];
		if (e.count <= 0) continue;
		if (e.delayFrames > 0) m_pending.push_back({ name, i, ctx, m_tick + (uint64_t)e.delayFrames });
		else SpawnEmitter(e, ctx, e.count);
	}
}

int VfxLibrary::PlayLooped(const std::string& name, const VfxContext& ctx)
{
	if (!Has(name)) return 0;
	Play(name, ctx); // its bursts once
	const int handle = m_nextHandle++;
	m_loops[handle] = { name, ctx, {} };
	return handle;
}

void VfxLibrary::Stop(int handle) { m_loops.erase(handle); }

void VfxLibrary::SetLoopContext(int handle, const VfxContext& ctx)
{
	auto it = m_loops.find(handle);
	if (it != m_loops.end()) it->second.ctx = ctx;
}

void VfxLibrary::StopAll()
{
	m_loops.clear();
	m_pending.clear();
}

void VfxLibrary::Update(float gameDeltaTime)
{
	// delays are in ticks (frames at 60, real time): a flash's follow-up ring lands 3 f later even at 0.1x.
	// Due ticks: a Play made in tick K (gameplay plays before this Update) has due K + N; the check runs BEFORE the
	// tick advances, so it spawns in tick K + N: exactly N frames later (a countdown spawned one frame early).
	for (size_t i = 0; i < m_pending.size();)
	{
		if (m_pending[i].dueTick <= m_tick)
		{
			const Pending p = m_pending[i];
			m_pending.erase(m_pending.begin() + i);
			auto it = m_effects.find(p.effect);
			if (it != m_effects.end() && p.emitter < it->second.emitters.size())
				SpawnEmitter(it->second.emitters[p.emitter], p.ctx, it->second.emitters[p.emitter].count);
			continue;
		}
		++i;
	}
	++m_tick;
	// looped emitters: `rate` per second of WORLD time (a fire slows with the slow-mo like its particles)
	const float dt = gameDeltaTime;
	for (auto& [handle, loop] : m_loops)
	{
		auto it = m_effects.find(loop.effect);
		if (it == m_effects.end()) continue;
		loop.carry.resize(it->second.emitters.size(), 0.0f);
		for (size_t i = 0; i < it->second.emitters.size(); ++i)
		{
			const Emitter& e = it->second.emitters[i];
			if (e.rate <= 0.0f) continue;
			loop.carry[i] += e.rate * loop.ctx.rateScale * dt;
			const int n = (int)loop.carry[i];
			loop.carry[i] -= n;
			if (n > 0) SpawnEmitter(e, loop.ctx, n);
		}
	}
	if (++m_watchTick % kWatchTicks == 0 && FilesChanged())
	{
		Debug::Log(L"VFX: files changed on disk: reloading\n");
		Reload();
	}
}

bool VfxLibrary::FilesChanged()
{
	std::error_code ec;
	size_t seen = 0;
	for (const auto& entry : std::filesystem::directory_iterator(m_folder, ec))
	{
		++seen;
		auto it = m_stamps.find(entry.path().string());
		const auto stamp = std::filesystem::last_write_time(entry.path(), ec);
		if (it == m_stamps.end() || it->second != stamp) return true;
	}
	return seen != m_stamps.size(); // a file removed
}

void VfxLibrary::SpawnEmitter(const Emitter& e, const VfxContext& ctx, int count)
{
	std::uniform_real_distribution<float> zeroOne(0.0f, 1.0f);
	auto pick = [&](const Range& r) { return r.min + (r.max - r.min) * zeroOne(m_rng); };
	XMVECTOR dir = XMLoadFloat3(&ctx.direction);
	dir = XMVectorGetX(XMVector3LengthSq(dir)) > 1e-8f ? XMVector3Normalize(dir) : XMVectorSet(0, 0, 1, 0);
	XMVECTOR up = XMVector3Normalize(XMLoadFloat3(&ctx.up));
	const XMVECTOR basis = e.velocityBasis == Emitter::Basis::Up ? up : dir;
	const XMVECTOR u = Perpendicular(basis), w = XMVector3Cross(basis, u);
	XMVECTOR origin = XMVectorAdd(XMLoadFloat3(&ctx.position),
		XMVectorAdd(XMVectorScale(dir, e.offsetAlong * ctx.scale), XMVectorScale(up, e.offsetUp * ctx.scale)));
	const float spread = tanf(XMConvertToRadians(std::clamp(e.spreadDeg, 0.0f, 179.0f) * 0.5f));

	for (int i = 0; i < count; ++i)
	{
		// where: a point, inside a sphere, on a disc / ring across the basis direction
		XMVECTOR offset = XMVectorZero();
		const float angle = (e.shape == Emitter::Shape::Ring ? (i + 0.3f * zeroOne(m_rng)) / (std::max)(count, 1) : zeroOne(m_rng)) * XM_2PI;
		const XMVECTOR around = XMVectorAdd(XMVectorScale(u, cosf(angle)), XMVectorScale(w, sinf(angle)));
		switch (e.shape)
		{
		case Emitter::Shape::Sphere:
		{
			XMVECTOR r = XMVectorSet(zeroOne(m_rng) * 2 - 1, zeroOne(m_rng) * 2 - 1, zeroOne(m_rng) * 2 - 1, 0);
			if (XMVectorGetX(XMVector3LengthSq(r)) > 1e-6f) r = XMVector3Normalize(r);
			offset = XMVectorScale(r, e.radius * ctx.scale * cbrtf(zeroOne(m_rng)));
			break;
		}
		case Emitter::Shape::Disc: offset = XMVectorScale(around, e.radius * ctx.scale * sqrtf(zeroOne(m_rng))); break;
		case Emitter::Shape::Ring: offset = XMVectorScale(around, e.radius * ctx.scale); break;
		default: break;
		}
		// which way: a cone round the basis, outward from the centre, or still
		XMVECTOR vdir = basis;
		switch (e.velocity)
		{
		case Emitter::Velocity::Cone:
		{
			const float a2 = zeroOne(m_rng) * XM_2PI, r2 = sqrtf(zeroOne(m_rng)) * spread;
			vdir = XMVector3Normalize(XMVectorAdd(basis, XMVectorScale(XMVectorAdd(XMVectorScale(u, cosf(a2)), XMVectorScale(w, sinf(a2))), r2)));
			break;
		}
		case Emitter::Velocity::Radial:
			vdir = XMVectorGetX(XMVector3LengthSq(offset)) > 1e-8f ? XMVector3Normalize(offset) : around;
			break;
		case Emitter::Velocity::None: vdir = XMVectorZero(); break;
		}
		ParticleSpawn s;
		s.look = e.look;
		XMStoreFloat3(&s.position, XMVectorAdd(origin, offset));
		XMStoreFloat3(&s.velocity, XMVectorScale(vdir, pick(e.speed) * ctx.scale));
		XMVECTOR axis = e.axisAlongVelocity ? vdir : (e.axis == Emitter::Basis::Up ? up : dir);
		if (XMVectorGetX(XMVector3LengthSq(axis)) < 1e-8f) axis = up;
		XMStoreFloat3(&s.axis, axis);
		s.size = pick(e.size) * ctx.scale;
		s.life = pick(e.life) * ctx.lifeScale;
		s.rotation = pick(e.rotation);
		s.spin = pick(e.spin);
		s.gravityScale = e.gravity;
		s.drag = e.drag;
		s.tint = ctx.tint;
		s.startFrame = zeroOne(m_rng); // 0..1 x the sheet's frames, used only by looks with randomFrame
		m_particles->Spawn(s);
	}
}

void VfxLibrary::DrawDebugUI(const std::function<VfxContext()>& where)
{
	ImGui::Text("%s  ·  live particles %zu / %d  ·  big quads evicted %d  ·  refused (buffer full) %d", m_status.c_str(),
		m_particles ? m_particles->LiveCount() : 0, ParticleSystem::kMaxParticles,
		m_particles ? m_particles->Evicted() : 0, m_particles ? m_particles->Refused() : 0);
	if (ImGui::Button("Reload effects")) Reload();
	ImGui::SameLine();
	if (ImGui::Button("Stop loops")) StopAll();
	ImGui::TextDisabled("Files: %s*.vfx.json (hot reload). Play = at the player, toward the enemy.", m_folder.c_str());
	for (const auto& [name, effect] : m_effects)
	{
		ImGui::PushID(name.c_str());
		if (ImGui::SmallButton("Play")) Play(name, where());
		ImGui::SameLine();
		if (ImGui::SmallButton("Loop")) PlayLooped(name, where());
		ImGui::SameLine();
		ImGui::Text("%s (%zu emitters)", name.c_str(), effect.emitters.size());
		ImGui::PopID();
	}
}

VfxContext VfxLibrary::AtFeet(const GameObject& body, float offsetY, float scale)
{
	const DirectX::XMFLOAT3 p = body.transform->GetPosition();
	const float yaw = DirectX::XMConvertToRadians(body.transform->GetRotation().y);
	VfxContext ctx;
	ctx.position = { p.x, p.y + offsetY, p.z };
	ctx.direction = { sinf(yaw), 0.0f, cosf(yaw) };
	ctx.scale = scale;
	return ctx;
}
