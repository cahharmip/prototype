#include "StageCollisionTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Data/DataReader.h"
#include <algorithm>

using nlohmann::json;

void StageCollisionTuning::Read(DataReader& section)
{
	section.Flag("on", isOn);
	section.Number("stepHeight", stepHeight, 0.0f, 1.0f);
	section.Number("skin", skin, 0.001f, 0.05f);
	section.Whole("maxSlides", maxSlides, 1, 4);
	Validate();
}

json StageCollisionTuning::ToJson() const
{
	return { { "on", isOn }, { "stepHeight", stepHeight }, { "skin", skin }, { "maxSlides", maxSlides } };
}

void StageCollisionTuning::DrawUI(float lowestBodyHeight)
{
	ImGui::Checkbox("Stage collision (walls stop the fighters)", &isOn);
	// the step can't reach a body's height: walls would be off for that body
	ImGui::SliderFloat("Step height (m, lower is walked over)", &stepHeight, 0.0f, (std::min)(1.0f, lowestBodyHeight - kMinBodyAboveStep));
	ImGui::SliderFloat("Skin (m left to the wall)", &skin, 0.001f, 0.05f);
	ImGui::SliderInt("Slides per step", &maxSlides, 1, 4);
	ImGui::TextDisabled("Body sizes: each actor's bodyRadius / bodyHeight stats (Actor Editor)");
}

void StageCollisionTuning::Validate()
{
	using SettingsClamp::Clamp;
	Clamp(stepHeight, 0.0f, 1.0f);
	Clamp(skin, 0.001f, 0.05f);
	Clamp(maxSlides, 1, 4);
}
