#include "EmberTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Data/DataReader.h"

using nlohmann::json;

void EmberTuning::Read(DataReader& section)
{
	section.Flag("on", isOn);
	section.Number("perSecond", perSecond, 0.0f, 80.0f);
	section.Number("radius", radius, 2.0f, 40.0f);
	section.Number("rise", rise, 0.0f, 3.0f);
	section.Color3("color", color, 0.0f, 1.0f);
	section.Number("length", length, 0.05f, 1.0f);
	section.Number("width", width, 0.01f, 0.1f);
	section.Number("lifeMin", lifeMin, 0.5f, 6.0f);
	section.Number("lifeMax", lifeMax, 0.5f, 8.0f); // max < min is harmless (a lerp), like the sliders allow
	section.Number("heightMax", heightMax, 0.5f, 10.0f);
	Validate();
}

json EmberTuning::ToJson() const
{
	return { { "on", isOn }, { "perSecond", perSecond }, { "radius", radius }, { "rise", rise },
		{ "color", JsonUtil::Vec3(color) }, { "length", length }, { "width", width }, { "lifeMin", lifeMin },
		{ "lifeMax", lifeMax }, { "heightMax", heightMax } };
}

void EmberTuning::DrawUI()
{
	ImGui::SeparatorText("Embers");
	ImGui::Checkbox("Embers", &isOn);
	ImGui::SliderFloat("Embers per second", &perSecond, 0.0f, 80.0f);
	ImGui::SliderFloat("Ember area radius (m)", &radius, 2.0f, 40.0f);
	ImGui::SliderFloat("Ember rise (m/s)", &rise, 0.0f, 3.0f);
	ImGui::SliderFloat("Ember start height max (m)", &heightMax, 0.5f, 10.0f);
	ImGui::SliderFloat("Ember length", &length, 0.05f, 1.0f);
	ImGui::SliderFloat("Ember width", &width, 0.01f, 0.1f);
	ImGui::SliderFloat("Ember life min (s)", &lifeMin, 0.5f, 6.0f);
	ImGui::SliderFloat("Ember life max (s)", &lifeMax, 0.5f, 8.0f);
	ImGui::ColorEdit3("Ember colour", &color.x, ImGuiColorEditFlags_Float);
}

void EmberTuning::Validate()
{
	using SettingsClamp::Clamp;
	Clamp(perSecond, 0.0f, 80.0f);
	Clamp(radius, 2.0f, 40.0f);
	Clamp(rise, 0.0f, 3.0f);
	Clamp(color, 0.0f, 1.0f);
	Clamp(length, 0.05f, 1.0f);
	Clamp(width, 0.01f, 0.1f);
	Clamp(lifeMin, 0.5f, 6.0f);
	Clamp(lifeMax, 0.5f, 8.0f);
	Clamp(heightMax, 0.5f, 10.0f);
}
