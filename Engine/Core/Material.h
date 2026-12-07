#pragma once
#include "../pch.h"
#include "../Types.h"
#include "../Library/nlohmann/json_fwd.hpp"

class Material
{
public:
	enum class ShadingModel { Default, Skin, Metal };
	static const wchar_t* PixelShaderFor(ShadingModel model);
	static const char* ModelName(ShadingModel model);
	static ShadingModel ModelFromName(const std::string& name);

	Material();
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, ShadingModel model);
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename);
	void Bind(ID3D11DeviceContext* context) const;

	ShadingModel GetShadingModel() const { return m_shadingModel; }
	void  SetSpecularIntensity(float s) { m_specularIntensity = s; }
	float GetSpecularIntensity() const { return m_specularIntensity; }

	void ToJson(nlohmann::json& j) const;
	void FromJson(const nlohmann::json& j);
	void Validate();
	void DrawTuningUI();

	std::string slotName = "base";
	std::string mtrlname;
	std::string diffusetexturename;
	DirectX::XMFLOAT4   ambient;
	DirectX::XMFLOAT4	diffuse;
	DirectX::XMFLOAT4	specular;
	DirectX::XMFLOAT4	emission;
	bool textureEnable = false;
	float shininess = 32.0f;
	float roughness = 0.65f;
	float roughnessShiny = 0.25f;
	float rimStrength = 0.0f;
	float reflectance = 0.04f;
	DirectX::XMFLOAT3 rimColor{ 1.0f, 0.92f, 0.82f };
	float rimPower = 5.0f;
	float rimFollowSun = 0.6f;
	float rimLitSideOnly = 0.7f;
	float metalDiffuse = 0.3f;
	bool flipNormalGreen = false;
	float skinAmount = 1.0f;
	DirectX::XMFLOAT3 skinWrap{ 0.55f, 0.22f, 0.14f };
	float skinRoughness = 0.5f;
	float skinNormalBlur = 2.5f;
	float skinEnvScale = 0.35f;
	float skinF0 = 0.028f;
	bool hasNormalMap = false;
	bool hasSpecularMap = false;
private:
	ShadingModel m_shadingModel = ShadingModel::Default;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_Layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_materialCBuffer;
	float m_specularIntensity = 1.0f;
};
