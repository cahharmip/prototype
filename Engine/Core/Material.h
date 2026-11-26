#pragma once
#include "../pch.h"
#include "../Types.h"

class Material
{
public:
	Material();
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename); // compiles shader
	void Bind(ID3D11DeviceContext* context) const;  // set shader

	void  SetSpecularIntensity(float s) { m_specularIntensity = s; }
	float GetSpecularIntensity() const { return m_specularIntensity; }
	std::string mtrlname;
	std::string diffusetexturename;
	DirectX::XMFLOAT4   ambient;
	DirectX::XMFLOAT4	diffuse;
	DirectX::XMFLOAT4	specular;
	DirectX::XMFLOAT4	emission;
	bool textureEnable = false;
	float shininess = 32.0f;
	// R05 (TUNE per model: F1 > Materials)
	float roughness = 0.65f;
	float roughnessShiny = 0.25f;
	float rimStrength = 0.0f;
	float reflectance = 0.04f;
	DirectX::XMFLOAT3 rimColor{ 1.0f, 0.92f, 0.82f }; // linear light: warm, like the sun behind
	float rimPower = 5.0f;        // edge width: higher = thinner
	float rimFollowSun = 0.6f;    // 0 = the rim comes from above, 1 = from the sun's side
	float rimLitSideOnly = 0.7f;  // 0 = all round the silhouette (reads as plastic), 1 = only where the light is
	bool hasNormalMap = false;
	bool hasSpecularMap = false;
	void DrawTuningUI();
private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS = nullptr; //vertex shader
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS = nullptr; // pixel shader
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_Layout = nullptr; // input layout
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_materialCBuffer; //b2
	float m_specularIntensity = 1.0f; //(0-1)
};