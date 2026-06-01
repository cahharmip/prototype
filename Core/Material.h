#pragma once
#include "../../pch.h"
#include "../../Types.h"

class Material
{
public:
	Material();
	bool Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename); // compiles shader
	void Bind(ID3D11DeviceContext* context) const;  // set shader

	void  SetShininess(float s) { m_shininess = s; }
	float GetShininess() const { return m_shininess; }
	void  SetSpecularIntensity(float s) { m_specularIntensity = s; }
	float GetSpecularIntensity() const { return m_specularIntensity; }
private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS = nullptr; //vertex shader
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS = nullptr; // pixel shader
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_Layout = nullptr; // input layout
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_materialCBuffer; //b2
	float m_shininess = 32.0f;
	float m_specularIntensity = 1.0f; //(0-1)
};