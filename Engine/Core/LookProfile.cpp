#include "LookProfile.h"
#include "JsonUtil.h"
#include "../Library/imgui/imgui.h"
#include <fstream>
#include <cmath>

using nlohmann::json;
using namespace JsonUtil;
using DirectX::XMFLOAT3;


XMFLOAT3 LookProfile::SunDirection() const
{
	const float p = DirectX::XMConvertToRadians(sunPitch), y = DirectX::XMConvertToRadians(sunYaw);
	return { cosf(p) * sinf(y), -sinf(p), cosf(p) * cosf(y) };
}

XMFLOAT3 LookProfile::FillDirection() const
{
	XMFLOAT3 k = SunDirection();
	const float yaw = atan2f(k.x, k.z) + DirectX::XMConvertToRadians(fillYaw);
	const float pitch = DirectX::XMConvertToRadians(fillPitch);
	return { cosf(pitch) * sinf(yaw), -sinf(pitch), cosf(pitch) * cosf(yaw) };
}

bool LookProfile::Save(const std::string& path) const
{
	json j;
	j["sun"] = { { "pitch", sunPitch }, { "yaw", sunYaw }, { "color", Vec3(sunColor) }, { "intensity", sunIntensity }, { "ambient", Vec3(ambient) } };
	j["hemisphere"] = { { "strength", hemiStrength }, { "sky", Vec3(skyColor) }, { "ground", Vec3(groundColor) } };
	j["fill"] = { { "strength", fillStrength }, { "color", Vec3(fillColor) }, { "yaw", fillYaw }, { "pitch", fillPitch } };
	j["fog"] = { { "on", fogOn }, { "density", fogDensity }, { "falloff", fogFalloff }, { "start", fogStart }, { "maxOpacity", fogMaxOpacity },
		{ "color", Vec3(fogColor) }, { "sunColor", Vec3(fogSunColor) }, { "sunPower", fogSunPower } };
	j["envStrength"] = envStrength;
	j["focusHeight"] = focusHeight;
	j["shadow"] = { { "enabled", shadow.enabled }, { "halfSize", shadow.halfSize }, { "depthRange", shadow.depthRange },
		{ "strength", shadow.strength }, { "normalOffset", shadow.normalOffset }, { "depthBias", shadow.depthBias }, { "pcfRadius", shadow.pcfRadius } };
	const PostSettings& p = post;
	j["post"] = {
		{ "exposureEV", p.exposureEV }, { "toneMap", (int)p.op },
		{ "bloom", { { "on", p.bloomOn }, { "intensity", p.bloomIntensity }, { "radius", p.bloomRadius }, { "threshold", p.bloomThreshold } } },
		{ "grade", { { "on", p.gradeOn }, { "temperature", p.temperature }, { "contrast", p.contrast }, { "saturation", p.saturation },
			{ "shadowTint", Vec3(p.shadowTint) }, { "highlightTint", Vec3(p.highlightTint) }, { "vignette", p.vignette } } },
		{ "dof", { { "on", p.dofOn }, { "focusRange", p.focusRange }, { "farBlurDistance", p.farBlurDistance }, { "maxBlurPx", p.maxBlurPx } } },
		{ "shafts", { { "on", p.shaftsOn }, { "intensity", p.shaftIntensity }, { "decay", p.shaftDecay }, { "density", p.shaftDensity },
			{ "threshold", p.shaftThreshold }, { "sourceDepth", p.shaftSourceDepth }, { "color", Vec3(p.shaftColor) } } },
		{ "grain", p.grain }, { "chroma", p.chroma } };
	RoundAll(j);
	std::ofstream out(path);
	if (!out) return false;
	out << j.dump(2);
	return (bool)out;
}

bool LookProfile::Load(const std::string& path)
{
	std::ifstream in(path);
	if (!in) return false;
	json j = json::parse(in, nullptr, false);
	if (j.is_discarded() || !j.is_object()) return false;
	const json& sun = Section(j, "sun");
	Get(sun, "pitch", sunPitch); Get(sun, "yaw", sunYaw); Get(sun, "color", sunColor); Get(sun, "intensity", sunIntensity); Get(sun, "ambient", ambient);
	const json& hemi = Section(j, "hemisphere");
	Get(hemi, "strength", hemiStrength); Get(hemi, "sky", skyColor); Get(hemi, "ground", groundColor);
	const json& fill = Section(j, "fill");
	Get(fill, "strength", fillStrength); Get(fill, "color", fillColor); Get(fill, "yaw", fillYaw); Get(fill, "pitch", fillPitch);
	const json& fog = Section(j, "fog");
	Get(fog, "on", fogOn); Get(fog, "density", fogDensity); Get(fog, "falloff", fogFalloff); Get(fog, "start", fogStart);
	Get(fog, "maxOpacity", fogMaxOpacity); Get(fog, "color", fogColor); Get(fog, "sunColor", fogSunColor); Get(fog, "sunPower", fogSunPower);
	Get(j, "envStrength", envStrength);
	Get(j, "focusHeight", focusHeight);
	const json& sh = Section(j, "shadow");
	Get(sh, "enabled", shadow.enabled); Get(sh, "halfSize", shadow.halfSize); Get(sh, "depthRange", shadow.depthRange);
	Get(sh, "strength", shadow.strength); Get(sh, "normalOffset", shadow.normalOffset); Get(sh, "depthBias", shadow.depthBias);
	Get(sh, "pcfRadius", shadow.pcfRadius);
	const json& pj = Section(j, "post");
	PostSettings& p = post;
	Get(pj, "exposureEV", p.exposureEV);
	int op = (int)p.op; Get(pj, "toneMap", op); p.op = (PostSettings::Operator)op;
	const json& b = Section(pj, "bloom");
	Get(b, "on", p.bloomOn); Get(b, "intensity", p.bloomIntensity); Get(b, "radius", p.bloomRadius); Get(b, "threshold", p.bloomThreshold);
	const json& g = Section(pj, "grade");
	Get(g, "on", p.gradeOn); Get(g, "temperature", p.temperature); Get(g, "contrast", p.contrast); Get(g, "saturation", p.saturation);
	Get(g, "shadowTint", p.shadowTint); Get(g, "highlightTint", p.highlightTint); Get(g, "vignette", p.vignette);
	const json& d = Section(pj, "dof");
	Get(d, "on", p.dofOn); Get(d, "focusRange", p.focusRange); Get(d, "farBlurDistance", p.farBlurDistance); Get(d, "maxBlurPx", p.maxBlurPx);
	const json& s = Section(pj, "shafts");
	Get(s, "on", p.shaftsOn); Get(s, "intensity", p.shaftIntensity); Get(s, "decay", p.shaftDecay); Get(s, "density", p.shaftDensity);
	Get(s, "threshold", p.shaftThreshold); Get(s, "sourceDepth", p.shaftSourceDepth); Get(s, "color", p.shaftColor);
	Get(pj, "grain", p.grain); Get(pj, "chroma", p.chroma);
	Validate();
	return true;
}

void LookProfile::DrawTuningUI(unsigned shadowMapSize)
{
	ImGui::SeparatorText("Sun");
	ImGui::SliderFloat("Sun pitch (down)", &sunPitch, 5.0f, 90.0f);
	ImGui::SliderFloat("Sun yaw", &sunYaw, -180.0f, 180.0f);
	ImGui::ColorEdit3("Sun colour", &sunColor.x, ImGuiColorEditFlags_Float);
	ImGui::SliderFloat("Sun intensity", &sunIntensity, 0.0f, 4.0f);
	ImGui::ColorEdit3("Flat ambient", &ambient.x, ImGuiColorEditFlags_Float);
	ImGui::SeparatorText("Shadow map (R02)");
	shadow.DrawTuningUI(shadowMapSize);
	ImGui::SliderFloat("Focus height (m)", &focusHeight, 0.0f, 3.0f);
	ImGui::SeparatorText("Height fog (R04)");
	ImGui::Checkbox("Fog", &fogOn);
	ImGui::SliderFloat("Fog density", &fogDensity, 0.0f, 0.06f, "%.4f");
	ImGui::SliderFloat("Fog height falloff", &fogFalloff, 0.0f, 0.5f);
	ImGui::SliderFloat("Fog start (m)", &fogStart, 0.0f, 30.0f);
	ImGui::SliderFloat("Fog max opacity", &fogMaxOpacity, 0.0f, 1.0f);
	ImGui::ColorEdit3("Fog colour", &fogColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::ColorEdit3("Fog colour toward sun", &fogSunColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::SliderFloat("Fog sun glow sharpness", &fogSunPower, 1.0f, 32.0f);
	ImGui::SeparatorText("Sky & fill");
	ImGui::SliderFloat("Hemisphere strength", &hemiStrength, 0.0f, 2.0f);
	ImGui::ColorEdit3("Sky colour (from above)", &skyColor.x);
	ImGui::ColorEdit3("Ground colour (from below)", &groundColor.x);
	ImGui::SliderFloat("Fill strength", &fillStrength, 0.0f, 1.5f);
	ImGui::ColorEdit3("Fill colour", &fillColor.x);
	ImGui::SliderFloat("Fill yaw (from the sun)", &fillYaw, -180.0f, 180.0f);
	ImGui::SliderFloat("Fill pitch (down)", &fillPitch, -10.0f, 89.0f);
	ImGui::SliderFloat("Sky reflections", &envStrength, 0.0f, 3.0f);
	ImGui::SeparatorText("Exposure, bloom, grade, depth of field, shafts, lens");
	post.DrawTuningUI();
}

void LookProfile::Validate()
{
	Clamp(sunPitch, 5.0f, 90.0f);
	Clamp(sunYaw, -180.0f, 180.0f);
	Clamp(sunColor, 0.0f, 1.0f);
	Clamp(sunIntensity, 0.0f, 4.0f);
	Clamp(ambient, 0.0f, 1.0f);
	Clamp(hemiStrength, 0.0f, 2.0f);
	Clamp(skyColor, 0.0f, 1.0f);
	Clamp(groundColor, 0.0f, 1.0f);
	Clamp(fillStrength, 0.0f, 1.5f);
	Clamp(fillColor, 0.0f, 1.0f);
	Clamp(fillYaw, -180.0f, 180.0f);
	Clamp(fillPitch, -10.0f, 89.0f);
	Clamp(fogDensity, 0.0f, 0.06f);
	Clamp(fogFalloff, 0.0f, 0.5f);
	Clamp(fogStart, 0.0f, 30.0f);
	Clamp(fogMaxOpacity, 0.0f, 1.0f);
	Clamp(fogColor, 0.0f, 8.0f);
	Clamp(fogSunColor, 0.0f, 8.0f);
	Clamp(fogSunPower, 1.0f, 32.0f);
	Clamp(envStrength, 0.0f, 3.0f);
	Clamp(focusHeight, 0.0f, 3.0f);
	shadow.Validate();
	post.Validate();
}
