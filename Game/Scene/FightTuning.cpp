#include "FightTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <fstream>

using nlohmann::json;
using namespace JsonUtil;

namespace
{
	// fight.json keys of the hitVfx rows, in HitWeight::Index order
	const char* const kWeightKeys[HitWeight::kCount] = { "light", "medium", "heavy", "counter", "finisher" };
}


bool FightTuning::Save(const std::string& path) const
{
	json j;
	for (const ScreenProfile& p : screenProfiles)
		j["screenProfiles"][p.id] = { { "inFrames", p.inFrames }, { "outFrames", p.outFrames }, { "saturation", p.saturation },
			{ "bandStrength", p.bandStrength }, { "bandWidth", p.bandWidth }, { "bandColor", Vec3(p.bandColor) },
			{ "echo", { { "strength", p.echo.strength }, { "persistence", p.echo.persistence }, { "push", p.echo.push },
				{ "wobble", p.echo.wobble }, { "inner", p.echo.inner }, { "outer", p.echo.outer }, { "mix", p.echo.mix }, { "streaks", p.echo.streaks },
				{ "tint", Vec3(p.echo.tint) } } } };
	j["hurtFlash"] = { { "frames", hurtFlashFrames }, { "strength", hurtFlashStrength }, { "width", hurtFlashWidth }, { "color", Vec3(hurtFlashColor) } };
	j["embers"] = { { "on", embersOn }, { "perSecond", embersPerSecond }, { "radius", embersRadius }, { "rise", embersRise },
		{ "color", Vec3(emberColor) }, { "length", emberLength }, { "width", emberWidth }, { "lifeMin", emberLifeMin },
		{ "lifeMax", emberLifeMax }, { "heightMax", emberHeightMax } };
	j["sparkEmissive"] = sparkEmissive;
	j["blobWithShadows"] = blobWithShadows;
	for (int i = 0; i < HitWeight::kCount; ++i)
		j["hitVfx"][kWeightKeys[i]] = { { "effect", hitVfx[i].effect }, { "scale", hitVfx[i].scale } };
	RoundAll(j);
	std::ofstream out(path);
	if (!out) return false;
	out << j.dump(2);
	return (bool)out;
}

bool FightTuning::Load(const std::string& path)
{
	std::ifstream in(path);
	if (!in) return false;
	json j = json::parse(in, nullptr, false);
	if (j.is_discarded() || !j.is_object()) return false;
	if (auto list = j.find("screenProfiles"); list != j.end() && list->is_object())
	{
		// the file's profiles replace the code's (a profile the file leaves out is gone: the Director then refuses a
		// cue that names it, rather than playing a look nobody can see in the file)
		screenProfiles.clear();
		for (auto it = list->begin(); it != list->end(); ++it)
		{
			ScreenProfile p{ it.key() };
			Get(*it, "inFrames", p.inFrames); Get(*it, "outFrames", p.outFrames); Get(*it, "saturation", p.saturation);
			Get(*it, "bandStrength", p.bandStrength); Get(*it, "bandWidth", p.bandWidth); Get(*it, "bandColor", p.bandColor);
			if (auto e = it->find("echo"); e != it->end())
			{
				Get(*e, "strength", p.echo.strength); Get(*e, "persistence", p.echo.persistence); Get(*e, "push", p.echo.push);
				Get(*e, "wobble", p.echo.wobble); Get(*e, "inner", p.echo.inner); Get(*e, "outer", p.echo.outer);
				Get(*e, "mix", p.echo.mix); Get(*e, "streaks", p.echo.streaks); Get(*e, "tint", p.echo.tint);
			}
			else p.echo.strength = 0.0f; // a profile without an echo block has no echo (not the code's default one)
			screenProfiles.push_back(p);
		}
	}
	if (auto h = j.find("hurtFlash"); h != j.end())
	{
		Get(*h, "frames", hurtFlashFrames); Get(*h, "strength", hurtFlashStrength); Get(*h, "width", hurtFlashWidth); Get(*h, "color", hurtFlashColor);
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
	for (HitVfx& row : hitVfx) Clamp(row.scale, 0.1f, 4.0f);
}
