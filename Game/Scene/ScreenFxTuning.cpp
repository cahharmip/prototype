#include "ScreenFxTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Data/DataReader.h"

using nlohmann::json;
using JsonUtil::Vec3;

namespace
{
	// the ranges are the sliders' (EdgeEcho::Validate): a file can hold what the panel can
	void ReadEcho(DataReader& reader, EdgeEcho& echo)
	{
		reader.Number("strength", echo.strength, 0.0f, 1.0f);
		reader.Number("persistence", echo.persistence, 0.0f, 0.98f);
		reader.Number("push", echo.push, 0.0f, 0.06f);
		reader.Number("wobble", echo.wobble, 0.0f, 0.02f);
		reader.Number("inner", echo.inner, 0.0f, 1.4f);
		reader.Number("outer", echo.outer, 0.05f, 1.5f);
		if (echo.outer <= echo.inner) reader.Problems().Warn(reader.Where() + ": outer must be greater than inner (the echo has no band)");
		reader.Number("mix", echo.mix, 0.0f, 1.0f);
		reader.Number("streaks", echo.streaks, 0.0f, 1.0f);
		reader.Color3("tint", echo.tint, 0.0f, 4.0f);
		reader.Number("rayCount", echo.rayCount, 4.0f, 256.0f);
		reader.Number("rayDrift", echo.rayDrift, 0.0f, 10.0f);
		reader.Number("rayContrast", echo.rayContrast, 0.0f, 5.0f);
		reader.Number("rayCut", echo.rayCut, 0.0f, 1.0f);
		reader.Number("rayDetail", echo.rayDetail, 0.0f, 1.0f);
		reader.Number("rayDetailScale", echo.rayDetailScale, 1.0f, 8.0f);
		reader.Number("rayDetailSpeed", echo.rayDetailSpeed, 0.0f, 5.0f);
		reader.Number("gustWaves", echo.gustWaves, 0.0f, 32.0f);
		reader.Number("gustSpeed", echo.gustSpeed, 0.0f, 10.0f);
		reader.Number("gustDetail", echo.gustDetail, 0.0f, 1.0f);
		reader.Number("gustDetailWaves", echo.gustDetailWaves, 0.0f, 64.0f);
		reader.Number("gustDetailSpeed", echo.gustDetailSpeed, 0.0f, 10.0f);
		reader.Number("maxCatchUpSteps", echo.maxCatchUpSteps, 1.0f, 10.0f);
	}
}

void ScreenFxTuning::Read(DataReader& section)
{
	// the file's profiles replace the code's: a profile the file leaves out is gone (the Director refuses a cue that
	// names it), rather than playing a look nobody can see in the file
	if (section.Has("screenProfiles"))
	{
		DataReader profiles = section.Child("screenProfiles");
		screenProfiles.clear();
		for (const std::string& id : profiles.Keys())
		{
			DataReader entry = profiles.Child(id);
			ScreenProfile profile{ id };
			entry.Whole("inFrames", profile.inFrames, 1, 30);
			entry.Whole("outFrames", profile.outFrames, 1, 60);
			entry.Number("saturation", profile.saturation, 0.0f, 1.0f);
			entry.Number("bandStrength", profile.bandStrength, 0.0f, 1.0f);
			entry.Number("bandWidth", profile.bandWidth, 0.05f, 0.5f);
			entry.Color3("bandColor", profile.bandColor, 0.0f, 1.0f);
			// a profile without an echo block has no echo (not the code's default one)
			if (!entry.Has("echo")) profile.echo.strength = 0.0f;
			else
			{
				DataReader echo = entry.Child("echo");
				ReadEcho(echo, profile.echo);
			}
			screenProfiles.push_back(profile);
		}
	}
	DataReader flash = section.Child("hurtFlash");
	flash.Whole("frames", hurtFlashFrames, 1, 60);
	flash.Number("strength", hurtFlashStrength, 0.0f, 1.0f);
	flash.Number("width", hurtFlashWidth, 0.05f, 0.5f);
	flash.Color3("color", hurtFlashColor, 0.0f, 1.0f);
	Validate();
}

json ScreenFxTuning::ToJson() const
{
	json file;
	for (const ScreenProfile& profile : screenProfiles)
	{
		const EdgeEcho& echo = profile.echo;
		file["screenProfiles"][profile.id] = { { "inFrames", profile.inFrames }, { "outFrames", profile.outFrames }, { "saturation", profile.saturation },
			{ "bandStrength", profile.bandStrength }, { "bandWidth", profile.bandWidth }, { "bandColor", Vec3(profile.bandColor) },
			{ "echo", { { "strength", echo.strength }, { "persistence", echo.persistence }, { "push", echo.push },
				{ "wobble", echo.wobble }, { "inner", echo.inner }, { "outer", echo.outer }, { "mix", echo.mix }, { "streaks", echo.streaks },
				{ "tint", Vec3(echo.tint) }, { "rayCount", echo.rayCount }, { "rayDrift", echo.rayDrift },
				{ "rayContrast", echo.rayContrast }, { "rayCut", echo.rayCut }, { "rayDetail", echo.rayDetail },
				{ "rayDetailScale", echo.rayDetailScale }, { "rayDetailSpeed", echo.rayDetailSpeed },
				{ "gustWaves", echo.gustWaves }, { "gustSpeed", echo.gustSpeed }, { "gustDetail", echo.gustDetail },
				{ "gustDetailWaves", echo.gustDetailWaves }, { "gustDetailSpeed", echo.gustDetailSpeed },
				{ "maxCatchUpSteps", echo.maxCatchUpSteps } } } };
	}
	file["hurtFlash"] = { { "frames", hurtFlashFrames }, { "strength", hurtFlashStrength }, { "width", hurtFlashWidth }, { "color", Vec3(hurtFlashColor) } };
	return file;
}

void ScreenFxTuning::DrawUI()
{
	for (ScreenProfile& profile : screenProfiles)
	{
		ImGui::PushID(profile.id.c_str());
		ImGui::SeparatorText(("Screen profile: " + profile.id).c_str());
		ImGui::SliderInt("In (ticks)", &profile.inFrames, 1, 30);
		ImGui::SliderInt("Out (ticks)", &profile.outFrames, 1, 60);
		ImGui::SliderFloat("Colour left at full", &profile.saturation, 0.0f, 1.0f);
		ImGui::SliderFloat("Edge band strength", &profile.bandStrength, 0.0f, 1.0f);
		ImGui::SliderFloat("Edge band width", &profile.bandWidth, 0.05f, 0.5f);
		ImGui::ColorEdit3("Edge band colour", &profile.bandColor.x);
		profile.echo.DrawTuningUI();
		ImGui::PopID();
	}
	ImGui::SeparatorText("Hurt flash");
	ImGui::SliderInt("Flash ticks", &hurtFlashFrames, 1, 60);
	ImGui::SliderFloat("Flash strength", &hurtFlashStrength, 0.0f, 1.0f);
	ImGui::SliderFloat("Flash width", &hurtFlashWidth, 0.05f, 0.5f);
	ImGui::ColorEdit3("Flash colour", &hurtFlashColor.x);
}

void ScreenFxTuning::Validate()
{
	using SettingsClamp::Clamp;
	for (ScreenProfile& profile : screenProfiles)
	{
		Clamp(profile.inFrames, 1, 30);
		Clamp(profile.outFrames, 1, 60);
		Clamp(profile.saturation, 0.0f, 1.0f);
		Clamp(profile.bandStrength, 0.0f, 1.0f);
		Clamp(profile.bandWidth, 0.05f, 0.5f);
		Clamp(profile.bandColor, 0.0f, 1.0f);
		profile.echo.Validate();
	}
	Clamp(hurtFlashFrames, 1, 60);
	Clamp(hurtFlashStrength, 0.0f, 1.0f);
	Clamp(hurtFlashWidth, 0.05f, 0.5f);
	Clamp(hurtFlashColor, 0.0f, 1.0f);
}
