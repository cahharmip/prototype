#include "FightTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <cstdio>
#include <algorithm>
#include <fstream>
#include <initializer_list>

using nlohmann::json;
using namespace JsonUtil;

namespace
{
	// S9a: the least a body's height may stand above stageCollision.stepHeight. Less would leave no band for walls
	// to block in, i.e. stage collision silently off for that body (a rule, not a tuning)
	constexpr float kMinBodyAboveStep = 0.1f; // m

	// fight.json keys of the hitVfx rows, in HitWeight::Index order
	const char* const kWeightKeys[HitWeight::kCount] = { "light", "medium", "heavy", "counter", "finisher" };
	// a splash's size and speed x: the slider's range is the file's (a file can hold what the panel can)
	constexpr float kSplashScaleMin = 0.1f, kSplashScaleMax = 4.0f;

	// Q-13 for the screen sections (screenProfiles, hurtFlash): every key known, present, the right type and in range,
	// or the whole file is refused with every problem listed. (embers / hitVfx effect + scale keep the older lenient reading.)
	std::string Fmt(float x) { char b[32]; snprintf(b, sizeof(b), "%g", x); return b; }

	struct Strict
	{
		std::vector<std::string>& problems;
		// keys this object may have; `renamed` = old key -> what to write now (said by name, never ignored)
		void Keys(const json& o, const std::string& where, std::initializer_list<const char*> known,
			std::initializer_list<std::pair<const char*, const char*>> renamed = {})
		{
			for (auto it = o.begin(); it != o.end(); ++it)
			{
				bool ok = false;
				for (const char* k : known) ok |= it.key() == k;
				if (ok) continue;
				std::string msg = where + ": unknown key \"" + it.key() + "\"";
				for (const auto& [old, now] : renamed) if (it.key() == old) msg = where + ": \"" + old + "\" was renamed: " + now;
				problems.push_back(msg);
			}
		}
		const json* Find(const json& o, const char* key, const std::string& where)
		{
			auto it = o.find(key);
			if (it == o.end()) { problems.push_back(where + ": \"" + key + "\" is missing"); return nullptr; }
			return &*it;
		}
		void Num(const json& o, const char* key, float& out, float lo, float hi, const std::string& where, bool whole = false)
		{
			const json* v = Find(o, key, where);
			if (v == nullptr) return;
			if (!v->is_number()) { problems.push_back(where + "." + key + " must be a number"); return; }
			const float x = v->get<float>();
			if (!(x >= lo && x <= hi)) { problems.push_back(where + "." + key + " = " + v->dump() + " is outside " + Fmt(lo) + " .. " + Fmt(hi)); return; }
			if (whole && x != std::floor(x)) { problems.push_back(where + "." + key + " = " + v->dump() + " must be a whole number"); return; }
			out = x;
		}
		void Int(const json& o, const char* key, int& out, int lo, int hi, const std::string& where)
		{
			float x = (float)out;
			Num(o, key, x, (float)lo, (float)hi, where, true);
			out = (int)x;
		}
		void Color(const json& o, const char* key, DirectX::XMFLOAT3& out, float lo, float hi, const std::string& where)
		{
			const json* v = Find(o, key, where);
			if (v == nullptr) return;
			if (!v->is_array() || v->size() != 3) { problems.push_back(where + "." + key + " must be 3 numbers"); return; }
			float c[3] = {};
			for (int i = 0; i < 3; ++i)
			{
				if (!(*v)[i].is_number() || !((*v)[i].get<float>() >= lo && (*v)[i].get<float>() <= hi))
				{
					problems.push_back(where + "." + key + " must be 3 numbers in " + Fmt(lo) + " .. " + Fmt(hi));
					return;
				}
				c[i] = (*v)[i].get<float>();
			}
			out = { c[0], c[1], c[2] };
		}
	};

	// the ranges are the sliders' (EdgeEcho::Validate / FightTuning::Validate): a file can hold what the panel can
	void ReadEcho(Strict& s, const json& e, EdgeEcho& echo, const std::string& where)
	{
		s.Keys(e, where, { "strength", "persistence", "push", "wobble", "inner", "outer", "mix", "streaks", "tint",
			"rayCount", "rayDrift", "rayContrast", "rayCut", "rayDetail", "rayDetailScale", "rayDetailSpeed",
			"gustWaves", "gustSpeed", "gustDetail", "gustDetailWaves", "gustDetailSpeed", "maxCatchUpSteps" });
		s.Num(e, "strength", echo.strength, 0.0f, 1.0f, where);
		s.Num(e, "persistence", echo.persistence, 0.0f, 0.98f, where);
		s.Num(e, "push", echo.push, 0.0f, 0.06f, where);
		s.Num(e, "wobble", echo.wobble, 0.0f, 0.02f, where);
		s.Num(e, "inner", echo.inner, 0.0f, 1.4f, where);
		s.Num(e, "outer", echo.outer, 0.05f, 1.5f, where);
		if (echo.outer <= echo.inner) s.problems.push_back(where + ": outer must be greater than inner");
		s.Num(e, "mix", echo.mix, 0.0f, 1.0f, where);
		s.Num(e, "streaks", echo.streaks, 0.0f, 1.0f, where);
		s.Color(e, "tint", echo.tint, 0.0f, 4.0f, where);
		s.Num(e, "rayCount", echo.rayCount, 4.0f, 256.0f, where, true);
		s.Num(e, "rayDrift", echo.rayDrift, 0.0f, 10.0f, where);
		s.Num(e, "rayContrast", echo.rayContrast, 0.0f, 5.0f, where);
		s.Num(e, "rayCut", echo.rayCut, 0.0f, 1.0f, where);
		s.Num(e, "rayDetail", echo.rayDetail, 0.0f, 1.0f, where);
		s.Num(e, "rayDetailScale", echo.rayDetailScale, 1.0f, 8.0f, where, true);
		s.Num(e, "rayDetailSpeed", echo.rayDetailSpeed, 0.0f, 5.0f, where);
		s.Num(e, "gustWaves", echo.gustWaves, 0.0f, 32.0f, where, true);
		s.Num(e, "gustSpeed", echo.gustSpeed, 0.0f, 10.0f, where);
		s.Num(e, "gustDetail", echo.gustDetail, 0.0f, 1.0f, where);
		s.Num(e, "gustDetailWaves", echo.gustDetailWaves, 0.0f, 64.0f, where, true);
		s.Num(e, "gustDetailSpeed", echo.gustDetailSpeed, 0.0f, 10.0f, where);
		s.Num(e, "maxCatchUpSteps", echo.maxCatchUpSteps, 1.0f, 10.0f, where);
	}
}


bool FightTuning::Save(const std::string& path) const
{
	json j;
	for (const ScreenProfile& p : screenProfiles)
		j["screenProfiles"][p.id] = { { "inFrames", p.inFrames }, { "outFrames", p.outFrames }, { "saturation", p.saturation },
			{ "bandStrength", p.bandStrength }, { "bandWidth", p.bandWidth }, { "bandColor", Vec3(p.bandColor) },
			{ "echo", { { "strength", p.echo.strength }, { "persistence", p.echo.persistence }, { "push", p.echo.push },
				{ "wobble", p.echo.wobble }, { "inner", p.echo.inner }, { "outer", p.echo.outer }, { "mix", p.echo.mix }, { "streaks", p.echo.streaks },
				{ "tint", Vec3(p.echo.tint) }, { "rayCount", p.echo.rayCount }, { "rayDrift", p.echo.rayDrift },
				{ "rayContrast", p.echo.rayContrast }, { "rayCut", p.echo.rayCut }, { "rayDetail", p.echo.rayDetail },
				{ "rayDetailScale", p.echo.rayDetailScale }, { "rayDetailSpeed", p.echo.rayDetailSpeed },
				{ "gustWaves", p.echo.gustWaves }, { "gustSpeed", p.echo.gustSpeed }, { "gustDetail", p.echo.gustDetail },
				{ "gustDetailWaves", p.echo.gustDetailWaves }, { "gustDetailSpeed", p.echo.gustDetailSpeed },
				{ "maxCatchUpSteps", p.echo.maxCatchUpSteps } } } };
	j["hurtFlash"] = { { "frames", hurtFlashFrames }, { "strength", hurtFlashStrength }, { "width", hurtFlashWidth }, { "color", Vec3(hurtFlashColor) } };
	j["embers"] = { { "on", embersOn }, { "perSecond", embersPerSecond }, { "radius", embersRadius }, { "rise", embersRise },
		{ "color", Vec3(emberColor) }, { "length", emberLength }, { "width", emberWidth }, { "lifeMin", emberLifeMin },
		{ "lifeMax", emberLifeMax }, { "heightMax", emberHeightMax } };
	j["stageCollision"] = { { "on", stage.on }, { "stepHeight", stage.stepHeight }, { "skin", stage.skin }, { "maxSlides", stage.maxSlides },
		{ "player", { { "radius", stage.player.radius }, { "height", stage.player.height } } },
		{ "enemy", { { "radius", stage.enemy.radius }, { "height", stage.enemy.height } } } };
	j["sparkEmissive"] = sparkEmissive;
	j["blobWithShadows"] = blobWithShadows;
	for (int i = 0; i < HitWeight::kCount; ++i)
		j["hitVfx"][kWeightKeys[i]] = { { "effect", hitVfx[i].effect }, { "scale", hitVfx[i].scale },
			{ "splash", hitVfx[i].splash }, { "splashScale", hitVfx[i].splashScale } };
	RoundAll(j);
	std::ofstream out(path);
	if (!out) return false;
	out << j.dump(2);
	return (bool)out;
}

bool FightTuning::Load(const std::string& path)
{
	std::vector<std::string> problems;
	json j;
	{
		std::ifstream in(path);
		if (!in) problems.push_back("cannot open the file");
		else
		{
			j = json::parse(in, nullptr, false);
			if (j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
		}
	}
	// read into a copy: a refused file changes nothing (the code defaults at start, the last good values on a reload)
	FightTuning next = *this;
	if (problems.empty())
	{
		Strict s{ problems };
		s.Keys(j, "file", { "screenProfiles", "hurtFlash", "stageCollision", "embers", "hitVfx", "sparkEmissive", "blobWithShadows" },
			{ { "slowMo", "it is screenProfiles.slowMo now (vignetteStrength / vignetteWidth / vignetteColor -> bandStrength / bandWidth / bandColor)" } });
		// the file's profiles replace the code's: a profile the file leaves out is gone (the Director refuses a cue that
		// names it), rather than playing a look nobody can see in the file
		const json* list = s.Find(j, "screenProfiles", "file");
		if (list != nullptr && !list->is_object()) problems.push_back("screenProfiles must be an object of profiles by id");
		else if (list != nullptr)
		{
			next.screenProfiles.clear();
			for (auto it = list->begin(); it != list->end(); ++it)
			{
				const std::string where = "screenProfiles." + it.key();
				ScreenProfile p{ it.key() };
				if (!it->is_object()) { problems.push_back(where + " must be an object"); continue; }
				s.Keys(*it, where, { "inFrames", "outFrames", "saturation", "bandStrength", "bandWidth", "bandColor", "echo" },
					{ { "vignetteStrength", "bandStrength" }, { "vignetteWidth", "bandWidth" }, { "vignetteColor", "bandColor" } });
				s.Int(*it, "inFrames", p.inFrames, 1, 30, where);
				s.Int(*it, "outFrames", p.outFrames, 1, 60, where);
				s.Num(*it, "saturation", p.saturation, 0.0f, 1.0f, where);
				s.Num(*it, "bandStrength", p.bandStrength, 0.0f, 1.0f, where);
				s.Num(*it, "bandWidth", p.bandWidth, 0.05f, 0.5f, where);
				s.Color(*it, "bandColor", p.bandColor, 0.0f, 1.0f, where);
				// a profile without an echo block has no echo (not the code's default one)
				if (auto e = it->find("echo"); e == it->end()) p.echo.strength = 0.0f;
				else if (!e->is_object()) problems.push_back(where + ".echo must be an object");
				else ReadEcho(s, *e, p.echo, where + ".echo");
				next.screenProfiles.push_back(p);
			}
		}
		if (const json* h = s.Find(j, "hurtFlash", "file"))
		{
			if (!h->is_object()) problems.push_back("hurtFlash must be an object");
			else
			{
				s.Keys(*h, "hurtFlash", { "frames", "strength", "width", "color" });
				s.Int(*h, "frames", next.hurtFlashFrames, 1, 60, "hurtFlash");
				s.Num(*h, "strength", next.hurtFlashStrength, 0.0f, 1.0f, "hurtFlash");
				s.Num(*h, "width", next.hurtFlashWidth, 0.05f, 0.5f, "hurtFlash");
				s.Color(*h, "color", next.hurtFlashColor, 0.0f, 1.0f, "hurtFlash");
			}
		}
		// the hit weights' splash columns are read strictly (Q-13): the rows' older effect / scale keys stay lenient below
		if (auto v = j.find("hitVfx"); v != j.end())
		{
			if (!v->is_object()) problems.push_back("hitVfx must be an object of rows by weight");
			else
			{
				s.Keys(*v, "hitVfx", { kWeightKeys[0], kWeightKeys[1], kWeightKeys[2], kWeightKeys[3], kWeightKeys[4] });
				for (int i = 0; i < HitWeight::kCount; ++i)
				{
					const std::string where = std::string("hitVfx.") + kWeightKeys[i];
					const json* row = s.Find(*v, kWeightKeys[i], "hitVfx");
					if (row == nullptr) continue;
					if (!row->is_object()) { problems.push_back(where + " must be an object"); continue; }
					s.Keys(*row, where, { "effect", "scale", "splash", "splashScale" });
					if (const json* name = s.Find(*row, "splash", where))
					{
						if (name->is_string()) next.hitVfx[i].splash = name->get<std::string>(); // "" = no splash for this weight
						else problems.push_back(where + ".splash must be an effect name (\"\" for none)");
					}
					s.Num(*row, "splashScale", next.hitVfx[i].splashScale, kSplashScaleMin, kSplashScaleMax, where);
				}
			}
		}
		if (const json* c = s.Find(j, "stageCollision", "file"))
		{
			if (!c->is_object()) problems.push_back("stageCollision must be an object");
			else
			{
				const std::string where = "stageCollision";
				s.Keys(*c, where, { "on", "stepHeight", "skin", "maxSlides", "player", "enemy" });
				if (const json* on = s.Find(*c, "on", where))
				{
					if (on->is_boolean()) next.stage.on = on->get<bool>();
					else problems.push_back(where + ".on must be true or false");
				}
				s.Num(*c, "stepHeight", next.stage.stepHeight, 0.0f, 1.0f, where);
				s.Num(*c, "skin", next.stage.skin, 0.001f, 0.05f, where);
				s.Int(*c, "maxSlides", next.stage.maxSlides, 1, 4, where);
				for (auto [key, body] : { std::pair{ "player", &next.stage.player }, std::pair{ "enemy", &next.stage.enemy } })
				{
					const std::string bw = where + "." + key;
					const json* b = s.Find(*c, key, where);
					if (b == nullptr) continue;
					if (!b->is_object()) { problems.push_back(bw + " must be an object"); continue; }
					s.Keys(*b, bw, { "radius", "height" });
					s.Num(*b, "radius", body->radius, 0.1f, 3.0f, bw);
					s.Num(*b, "height", body->height, 0.5f, 6.0f, bw);
					if (body->height < next.stage.stepHeight + kMinBodyAboveStep)
						problems.push_back(bw + ".height = " + Fmt(body->height) + " must be at least stageCollision.stepHeight (" +
							Fmt(next.stage.stepHeight) + ") + " + Fmt(kMinBodyAboveStep) + " m, or no wall can stop that body");
				}
			}
		}
	}
	if (!problems.empty())
	{
		std::wstring msg = L"FIGHT TUNING REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, nothing of it is used: the values from before stay):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	screenProfiles = next.screenProfiles;
	hurtFlashFrames = next.hurtFlashFrames;
	hurtFlashStrength = next.hurtFlashStrength;
	hurtFlashWidth = next.hurtFlashWidth;
	hurtFlashColor = next.hurtFlashColor;
	stage = next.stage;
	for (int i = 0; i < HitWeight::kCount; ++i)
	{
		hitVfx[i].splash = next.hitVfx[i].splash;
		hitVfx[i].splashScale = next.hitVfx[i].splashScale;
	}
	if (auto e = j.find("embers"); e != j.end())
	{
		Get(*e, "on", embersOn); Get(*e, "perSecond", embersPerSecond); Get(*e, "radius", embersRadius); Get(*e, "rise", embersRise);
		Get(*e, "color", emberColor); Get(*e, "length", emberLength); Get(*e, "width", emberWidth);
		Get(*e, "lifeMin", emberLifeMin); Get(*e, "lifeMax", emberLifeMax); Get(*e, "heightMax", emberHeightMax);
	}
	Get(j, "sparkEmissive", sparkEmissive);
	Get(j, "blobWithShadows", blobWithShadows);
	if (auto v = j.find("hitVfx"); v != j.end() && v->is_object())
		for (int i = 0; i < HitWeight::kCount; ++i)
			if (auto row = v->find(kWeightKeys[i]); row != v->end())
			{
				Get(*row, "effect", hitVfx[i].effect);
				Get(*row, "scale", hitVfx[i].scale);
			}
	Validate();
	return true;
}

void FightTuning::DrawFeedbackUI()
{
	for (ScreenProfile& p : screenProfiles)
	{
		ImGui::PushID(p.id.c_str());
		ImGui::SeparatorText(("Screen profile: " + p.id).c_str());
		ImGui::SliderInt("In (ticks)", &p.inFrames, 1, 30);
		ImGui::SliderInt("Out (ticks)", &p.outFrames, 1, 60);
		ImGui::SliderFloat("Colour left at full", &p.saturation, 0.0f, 1.0f);
		ImGui::SliderFloat("Edge band strength", &p.bandStrength, 0.0f, 1.0f);
		ImGui::SliderFloat("Edge band width", &p.bandWidth, 0.05f, 0.5f);
		ImGui::ColorEdit3("Edge band colour", &p.bandColor.x);
		p.echo.DrawTuningUI();
		ImGui::PopID();
	}
	ImGui::SeparatorText("Hurt flash (F10)");
	ImGui::SliderInt("Flash ticks", &hurtFlashFrames, 1, 60);
	ImGui::SliderFloat("Flash strength", &hurtFlashStrength, 0.0f, 1.0f);
	ImGui::SliderFloat("Flash width", &hurtFlashWidth, 0.05f, 0.5f);
	ImGui::ColorEdit3("Flash colour", &hurtFlashColor.x);
}

void FightTuning::DrawAtmosphereUI()
{
	ImGui::SeparatorText("Embers (R08)");
	ImGui::Checkbox("Embers", &embersOn);
	ImGui::SliderFloat("Embers per second", &embersPerSecond, 0.0f, 80.0f);
	ImGui::SliderFloat("Ember area radius (m)", &embersRadius, 2.0f, 40.0f);
	ImGui::SliderFloat("Ember rise (m/s)", &embersRise, 0.0f, 3.0f);
	ImGui::SliderFloat("Ember start height max (m)", &emberHeightMax, 0.5f, 10.0f);
	ImGui::SliderFloat("Ember length", &emberLength, 0.05f, 1.0f);
	ImGui::SliderFloat("Ember width", &emberWidth, 0.01f, 0.1f);
	ImGui::SliderFloat("Ember life min (s)", &emberLifeMin, 0.5f, 6.0f);
	ImGui::SliderFloat("Ember life max (s)", &emberLifeMax, 0.5f, 8.0f);
	ImGui::ColorEdit3("Ember colour", &emberColor.x, ImGuiColorEditFlags_Float);
	ImGui::SeparatorText("Sparks (R03)");
	ImGui::SliderFloat("Spark brightness (HDR)", &sparkEmissive, 0.5f, 30.0f);
	ImGui::Checkbox("Keep blob shadow with real shadows", &blobWithShadows);
	ImGui::SeparatorText("Hit effects (VFX scale per hit weight)");
	for (int i = 0; i < HitWeight::kCount; ++i)
		ImGui::SliderFloat((std::string(kWeightKeys[i]) + ": " + hitVfx[i].effect).c_str(), &hitVfx[i].scale, 0.1f, 4.0f);
	ImGui::SeparatorText("Impact splash (size per hit weight)");
	for (int i = 0; i < HitWeight::kCount; ++i)
		ImGui::SliderFloat((std::string(kWeightKeys[i]) + " splash: " + hitVfx[i].splash).c_str(), &hitVfx[i].splashScale, kSplashScaleMin, kSplashScaleMax);
}

void FightTuning::DrawStageUI()
{
	ImGui::Checkbox("Stage collision (walls stop the fighters)", &stage.on);
	// the step can't reach a body's height and a height can't drop to the step: either would switch walls off for
	// that body, and Save would write a file the next Load refuses
	const float lowestBody = (std::min)(stage.player.height, stage.enemy.height);
	ImGui::SliderFloat("Step height (m, lower is walked over)", &stage.stepHeight, 0.0f, (std::min)(1.0f, lowestBody - kMinBodyAboveStep));
	ImGui::SliderFloat("Skin (m left to the wall)", &stage.skin, 0.001f, 0.05f);
	ImGui::SliderInt("Slides per step", &stage.maxSlides, 1, 4);
	ImGui::SliderFloat("Player body radius (m)", &stage.player.radius, 0.1f, 3.0f);
	ImGui::SliderFloat("Player height (m)", &stage.player.height, (std::max)(0.5f, stage.stepHeight + kMinBodyAboveStep), 6.0f);
	ImGui::SliderFloat("Enemy body radius (m)", &stage.enemy.radius, 0.1f, 3.0f);
	ImGui::SliderFloat("Enemy height (m)", &stage.enemy.height, (std::max)(0.5f, stage.stepHeight + kMinBodyAboveStep), 6.0f);
}

void FightTuning::Validate()
{
	using SettingsClamp::Clamp;
	for (ScreenProfile& p : screenProfiles)
	{
		Clamp(p.inFrames, 1, 30);
		Clamp(p.outFrames, 1, 60);
		Clamp(p.saturation, 0.0f, 1.0f);
		Clamp(p.bandStrength, 0.0f, 1.0f);
		Clamp(p.bandWidth, 0.05f, 0.5f);
		Clamp(p.bandColor, 0.0f, 1.0f);
		p.echo.Validate();
	}
	Clamp(hurtFlashFrames, 1, 60);
	Clamp(hurtFlashStrength, 0.0f, 1.0f);
	Clamp(hurtFlashWidth, 0.05f, 0.5f);
	Clamp(hurtFlashColor, 0.0f, 1.0f);
	Clamp(embersPerSecond, 0.0f, 80.0f);
	Clamp(embersRadius, 2.0f, 40.0f);
	Clamp(embersRise, 0.0f, 3.0f);
	Clamp(emberColor, 0.0f, 1.0f);
	Clamp(emberLength, 0.05f, 1.0f);
	Clamp(emberWidth, 0.01f, 0.1f);
	Clamp(emberLifeMin, 0.5f, 6.0f);
	Clamp(emberLifeMax, 0.5f, 8.0f); // max < min is harmless (a lerp), like the sliders allow
	Clamp(emberHeightMax, 0.5f, 10.0f);
	Clamp(sparkEmissive, 0.5f, 30.0f);
	for (HitVfx& row : hitVfx) Clamp(row.scale, 0.1f, 4.0f); // splashScale: refused out of range at load, never clamped
	Clamp(stage.stepHeight, 0.0f, 1.0f);
	Clamp(stage.skin, 0.001f, 0.05f);
	Clamp(stage.maxSlides, 1, 4);
	for (StageBody* body : { &stage.player, &stage.enemy })
	{
		Clamp(body->radius, 0.1f, 3.0f);
		Clamp(body->height, (std::max)(0.5f, stage.stepHeight + kMinBodyAboveStep), 6.0f);
	}
}
