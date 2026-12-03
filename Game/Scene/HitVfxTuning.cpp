#include "HitVfxTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Data/DataReader.h"

using nlohmann::json;

namespace
{
	// the file's keys of the rows, in HitWeight::Index order
	const char* const kWeightKeys[HitWeight::kCount] = { "light", "medium", "heavy", "counter", "finisher" };
	constexpr float kScaleMin = 0.1f, kScaleMax = 4.0f;
}

void HitVfxTuning::Read(DataReader& section)
{
	DataReader table = section.Child("hitVfx");
	for (int weight = 0; weight < HitWeight::kCount; ++weight)
	{
		DataReader row = table.Child(kWeightKeys[weight]);
		row.Text("effect", rows[weight].effect);
		row.Number("scale", rows[weight].scale, kScaleMin, kScaleMax);
		row.Text("splash", rows[weight].splash); // "" = no splash for this weight
		row.Number("splashScale", rows[weight].splashScale, kScaleMin, kScaleMax);
	}
	section.Number("sparkEmissive", sparkEmissive, 0.5f, 30.0f);
	Validate();
}

json HitVfxTuning::ToJson() const
{
	json file;
	file["sparkEmissive"] = sparkEmissive;
	for (int weight = 0; weight < HitWeight::kCount; ++weight)
		file["hitVfx"][kWeightKeys[weight]] = { { "effect", rows[weight].effect }, { "scale", rows[weight].scale },
			{ "splash", rows[weight].splash }, { "splashScale", rows[weight].splashScale } };
	return file;
}

void HitVfxTuning::DrawUI()
{
	ImGui::SeparatorText("Sparks");
	ImGui::SliderFloat("Spark brightness (HDR)", &sparkEmissive, 0.5f, 30.0f);
	ImGui::SeparatorText("Hit effects (VFX scale per hit weight)");
	for (int weight = 0; weight < HitWeight::kCount; ++weight)
		ImGui::SliderFloat((std::string(kWeightKeys[weight]) + ": " + rows[weight].effect).c_str(), &rows[weight].scale, kScaleMin, kScaleMax);
	ImGui::SeparatorText("Impact splash (size per hit weight)");
	for (int weight = 0; weight < HitWeight::kCount; ++weight)
		ImGui::SliderFloat((std::string(kWeightKeys[weight]) + " splash: " + rows[weight].splash).c_str(), &rows[weight].splashScale, kScaleMin, kScaleMax);
}

void HitVfxTuning::Validate()
{
	using SettingsClamp::Clamp;
	Clamp(sparkEmissive, 0.5f, 30.0f);
	for (Row& row : rows) Clamp(row.scale, kScaleMin, kScaleMax);
}
