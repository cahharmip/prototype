#include "Material.h"
#include "JsonUtil.h"
#include "ResourceManager.h"
#include "../Shader/ShaderSlots.hlsli"
#include "../Library/imgui/imgui.h"

using nlohmann::json;
using namespace JsonUtil;

const wchar_t* Material::PixelShaderFor(ShadingModel model)
{
	switch (model)
	{
	case ShadingModel::Skin: return L"Engine/Shader/LitSkinPS.hlsl";
	case ShadingModel::Metal: return L"Engine/Shader/LitMetalPS.hlsl";
	default: return L"Engine/Shader/LitDefaultPS.hlsl";
	}
}

const char* Material::ModelName(ShadingModel model)
{
	switch (model)
	{
	case ShadingModel::Skin: return "skin";
	case ShadingModel::Metal: return "metal";
	default: return "default";
	}
}

Material::ShadingModel Material::ModelFromName(const std::string& name)
{
	if (name == "skin") return ShadingModel::Skin;
	if (name == "metal") return ShadingModel::Metal;
	return ShadingModel::Default;
}

Material::Material()
{
}

bool Material::Create(ID3D11Device* device, LPCWSTR vsFilename, ShadingModel model)
{
	m_shadingModel = model;
	return Create(device, vsFilename, PixelShaderFor(model));
}

bool Material::Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename)
{
	// R09 shader cache: a file is compiled once, every material using it shares the shader objects
	// (before: 7 compiles at load for the two characters, one per material)
	ResourceManager& resources = ResourceManager::GetInstance();
	const ResourceManager::VertexShaderEntry* vs = resources.GetVertexShader(vsFilename);
	ID3D11PixelShader* ps = resources.GetPixelShader(psFilename);
	if (vs == nullptr || ps == nullptr) return false;
	m_VS = vs->shader;
	m_Layout = vs->layout;
	m_PS = ps;

	CD3D11_BUFFER_DESC matDesc(sizeof(MaterialBufferData), D3D11_BIND_CONSTANT_BUFFER);
	if (FAILED(device->CreateBuffer(&matDesc, nullptr, &m_materialCBuffer)))
	{
		MessageBox(nullptr, L"Material: CreateBuffer (material) failed", L"Error", MB_OK);
		return false;
	}
	return true;
}

void Material::Bind(ID3D11DeviceContext* context) const
{
	context->IASetInputLayout(m_Layout.Get());
	context->VSSetShader(m_VS.Get(), nullptr, 0);
	context->PSSetShader(m_PS.Get(), nullptr, 0);

	MaterialBufferData matData = {};
	matData.specularIntensity = m_specularIntensity;
	matData.roughness = roughness;
	matData.roughnessShiny = roughnessShiny;
	matData.rimStrength = rimStrength;
	matData.hasNormalMap = hasNormalMap ? 1.0f : 0.0f;
	matData.hasSpecularMap = hasSpecularMap ? 1.0f : 0.0f;
	matData.reflectance = reflectance;
	matData.rimColorPower = { rimColor.x, rimColor.y, rimColor.z, rimPower };
	matData.rimFollowSun = rimFollowSun;
	matData.rimLitSideOnly = rimLitSideOnly;
	matData.metalDiffuse = metalDiffuse;
	matData.flipNormalGreen = flipNormalGreen ? 1.0f : 0.0f;
	matData.skinWrap = { skinWrap.x, skinWrap.y, skinWrap.z, skinAmount };
	matData.skinParams = { skinRoughness, skinNormalBlur, skinEnvScale, skinF0 };
	context->UpdateSubresource(m_materialCBuffer.Get(), 0, nullptr, &matData, 0, 0);
	context->PSSetConstantBuffers(SLOT_CB_MATERIAL, 1, m_materialCBuffer.GetAddressOf());
}


void Material::ToJson(json& j) const
{
	j["name"] = slotName;
	j["model"] = ModelName(m_shadingModel);
	j["specularIntensity"] = m_specularIntensity;
	j["roughness"] = roughness;
	j["roughnessShiny"] = roughnessShiny;
	j["reflectance"] = reflectance;
	j["metalDiffuse"] = metalDiffuse;
	j["flipNormalGreen"] = flipNormalGreen;
	j["rim"] = { { "strength", rimStrength }, { "color", Vec3(rimColor) }, { "power", rimPower },
		{ "followSun", rimFollowSun }, { "litSideOnly", rimLitSideOnly } };
	j["skin"] = { { "amount", skinAmount }, { "wrap", Vec3(skinWrap) }, { "roughness", skinRoughness },
		{ "normalBlur", skinNormalBlur }, { "envScale", skinEnvScale }, { "f0", skinF0 } };
	RoundAll(j);
}

void Material::FromJson(const json& j)
{
	Get(j, "name", slotName);
	Get(j, "specularIntensity", m_specularIntensity);
	Get(j, "roughness", roughness);
	Get(j, "roughnessShiny", roughnessShiny);
	Get(j, "reflectance", reflectance);
	Get(j, "metalDiffuse", metalDiffuse);
	Get(j, "flipNormalGreen", flipNormalGreen);
	if (auto r = j.find("rim"); r != j.end())
	{
		Get(*r, "strength", rimStrength); Get(*r, "color", rimColor); Get(*r, "power", rimPower);
		Get(*r, "followSun", rimFollowSun); Get(*r, "litSideOnly", rimLitSideOnly);
	}
	if (auto s = j.find("skin"); s != j.end())
	{
		Get(*s, "amount", skinAmount); Get(*s, "wrap", skinWrap); Get(*s, "roughness", skinRoughness);
		Get(*s, "normalBlur", skinNormalBlur); Get(*s, "envScale", skinEnvScale); Get(*s, "f0", skinF0);
	}
	Validate();
}

void Material::DrawTuningUI()
{
	ImGui::TextDisabled("shading model: %s", ModelName(m_shadingModel));
	switch (m_shadingModel)
	{
	case ShadingModel::Skin:
		ImGui::SliderFloat("Scatter amount", &skinAmount, 0.0f, 1.0f);
		ImGui::SliderFloat3("Light wrap R/G/B", &skinWrap.x, 0.0f, 1.0f);
		ImGui::SliderFloat("Roughness", &skinRoughness, 0.2f, 0.9f);
		ImGui::SliderFloat("Bump softening (mips)", &skinNormalBlur, 0.0f, 5.0f);
		ImGui::SliderFloat("Sky reflection", &skinEnvScale, 0.0f, 1.0f);
		ImGui::SliderFloat("Reflectance F0", &skinF0, 0.0f, 0.08f, "%.3f");
		break;
	case ShadingModel::Metal:
		ImGui::SliderFloat("Reflection strength (F0 x)", &m_specularIntensity, 0.0f, 2.0f);
		ImGui::SliderFloat("Roughness", &roughness, 0.05f, 1.0f);
		ImGui::SliderFloat("Diffuse kept (scratches, dirt)", &metalDiffuse, 0.0f, 1.0f);
		break;
	default:
		ImGui::SliderFloat("Specular strength", &m_specularIntensity, 0.0f, 2.0f);
		ImGui::SliderFloat("Roughness (dull parts)", &roughness, 0.05f, 1.0f);
		ImGui::SliderFloat("Roughness (shiny parts)", &roughnessShiny, 0.05f, 1.0f);
		ImGui::SliderFloat("Reflectance (no spec map)", &reflectance, 0.0f, 0.2f, "%.3f");
		break;
	}
	ImGui::Checkbox("Flip normal map green", &flipNormalGreen);
	ImGui::SeparatorText("Rim light");
	ImGui::SliderFloat("Rim strength", &rimStrength, 0.0f, 3.0f);
	ImGui::ColorEdit3("Rim colour", &rimColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::SliderFloat("Rim width (power)", &rimPower, 1.0f, 12.0f);
	ImGui::SliderFloat("Rim follows the sun", &rimFollowSun, 0.0f, 1.0f);
	ImGui::SliderFloat("Rim on lit side only", &rimLitSideOnly, 0.0f, 1.0f);
	ImGui::Text("normal map: %s   specular map: %s", hasNormalMap ? "yes" : "no", hasSpecularMap ? "yes" : "no");
}

void Material::Validate()
{
	Clamp(m_specularIntensity, 0.0f, 2.0f);
	Clamp(roughness, 0.05f, 1.0f);
	Clamp(roughnessShiny, 0.05f, 1.0f);
	Clamp(reflectance, 0.0f, 0.2f);
	Clamp(metalDiffuse, 0.0f, 1.0f);
	Clamp(rimStrength, 0.0f, 3.0f);
	Clamp(rimColor, 0.0f, 8.0f);
	Clamp(rimPower, 1.0f, 12.0f);
	Clamp(rimFollowSun, 0.0f, 1.0f);
	Clamp(rimLitSideOnly, 0.0f, 1.0f);
	Clamp(skinAmount, 0.0f, 1.0f);
	Clamp(skinWrap, 0.0f, 1.0f);
	Clamp(skinRoughness, 0.2f, 0.9f);
	Clamp(skinNormalBlur, 0.0f, 5.0f);
	Clamp(skinEnvScale, 0.0f, 1.0f);
	Clamp(skinF0, 0.0f, 0.08f);
}
