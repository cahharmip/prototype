#pragma once
#include "../pch.h"
#include "../Types.h"
#include "../Library/nlohmann/json_fwd.hpp" // the full header only in the .cpp files: it is 25k lines

// One material = a shader pair + its parameters (SLOT_CB_MATERIAL). R07: the pixel shader is chosen by the
// shading model (Default / Skin / Metal permutations of LitCommon.hlsli). R09: shaders come from the
// ResourceManager's shader cache (compiled once per file), parameters load from / save to JSON (material files,
// see MaterialFile.h).
class Material
{
public:
	enum class ShadingModel { Default, Skin, Metal };
	static const wchar_t* PixelShaderFor(ShadingModel model); // the ONE place a model maps to its shader file
	static const char* ModelName(ShadingModel model);         // "default" / "skin" / "metal" (JSON + UI)
	static ShadingModel ModelFromName(const std::string& name);

	Material();
	// a lit material: the shading model picks the pixel shader
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, ShadingModel model);
	// any other shader pair (floor, blob shadow, skybox...)
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename);
	void Bind(ID3D11DeviceContext* context) const;

	ShadingModel GetShadingModel() const { return m_shadingModel; }
	void  SetSpecularIntensity(float s) { m_specularIntensity = s; }
	float GetSpecularIntensity() const { return m_specularIntensity; }

	// R09: every tunable below round-trips through JSON (missing keys keep their current value)
	void ToJson(nlohmann::json& j) const;
	void FromJson(const nlohmann::json& j); // ends with Validate()
	void Validate();                        // clamp to the slider ranges
	void DrawTuningUI();

	std::string slotName = "base";
	std::string mtrlname;
	std::string diffusetexturename;
	DirectX::XMFLOAT4   ambient;
	DirectX::XMFLOAT4	diffuse;
	DirectX::XMFLOAT4	specular;
	DirectX::XMFLOAT4	emission;
	bool textureEnable = false;
	float shininess = 32.0f; // imported from the model file; not used by the shaders since R05
	// R05 (TUNE per slot: Materials panel)
	float roughness = 0.65f;
	float roughnessShiny = 0.25f;
	float rimStrength = 0.0f;
	float reflectance = 0.04f;
	DirectX::XMFLOAT3 rimColor{ 1.0f, 0.92f, 0.82f }; // linear light: warm, like the sun behind
	float rimPower = 5.0f;        // edge width: higher = thinner
	float rimFollowSun = 0.6f;    // 0 = the rim comes from above, 1 = from the sun's side
	float rimLitSideOnly = 0.7f;  // 0 = all round the silhouette (reads as plastic), 1 = only where the light is
	float metalDiffuse = 0.3f;    // Metal: diffuse kept for the painted scratches / dirt (0 = pure metal)
	bool flipNormalGreen = false; // the normal map's convention (OpenGL green-up vs DirectX)
	// R06/R07 skin (the Skin shading model only)
	float skinAmount = 1.0f;                           // scatter amount: 0 = plain Lambert edge, 1 = full wrap
	DirectX::XMFLOAT3 skinWrap{ 0.55f, 0.22f, 0.14f }; // red wraps furthest: light travels under skin, red survives
	float skinRoughness = 0.5f;
	float skinNormalBlur = 2.5f;  // mips: small bumps soften in the diffuse (light spreads under the surface)
	float skinEnvScale = 0.35f;   // skin reflects little sky
	float skinF0 = 0.028f;        // measured skin reflectance (about 2.8 %)
	bool hasNormalMap = false;
	bool hasSpecularMap = false;
private:
	ShadingModel m_shadingModel = ShadingModel::Default;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;   // shared with every material using the same file (cache)
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_Layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_materialCBuffer; // this material's own parameters
	float m_specularIntensity = 1.0f;
};
