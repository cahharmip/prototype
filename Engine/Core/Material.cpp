#include "Material.h"
#include "../Library/imgui/imgui.h"

Material::Material()
{

}

bool Material::Create(ID3D11Device* device, LPCWSTR vsFilename, LPCWSTR psFilename)
{
	HRESULT hr;
	Microsoft::WRL::ComPtr<ID3D10Blob> VS;
	Microsoft::WRL::ComPtr<ID3D10Blob> PS;

	//load and complie shader
	hr = D3DCompileFromFile(
		vsFilename,
		nullptr,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		"main",
		"vs_5_0",
		0,
		0,
		&VS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: Complie vertex shaders  failed", L"Error", MB_OK);
		return false;
	}

	hr = D3DCompileFromFile(
		psFilename,
		nullptr,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		"main",
		"ps_5_0",
		0,
		0,
		&PS,
		nullptr
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: Complie pixel shaders failed", L"Error", MB_OK);
		return false;
	}

	// encapsulate both shaders into shader objects
	hr = device->CreateVertexShader(
		VS->GetBufferPointer(),
		VS->GetBufferSize(),
		NULL,
		&m_VS
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: CreateVertexShader failed", L"Error", MB_OK);
		return false;
	}

	hr = device->CreatePixelShader(
		PS->GetBufferPointer(),
		PS->GetBufferSize(),
		NULL,
		&m_PS
	);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: CreatePixelShader failed", L"Error", MB_OK);
		return false;
	}

	//create input layout object ***It should up to the shader*** right now hard code
	D3D11_INPUT_ELEMENT_DESC ied[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"COLOR", 0 , DXGI_FORMAT_R32G32B32A32_FLOAT, 0 , D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"NORMAL", 0 , DXGI_FORMAT_R32G32B32_FLOAT, 0 , D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"BONEINDICES", 0, DXGI_FORMAT_R32G32B32A32_SINT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"BONEWEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA},
	};

	hr = device->CreateInputLayout(ied, ARRAYSIZE(ied), VS->GetBufferPointer(), VS->GetBufferSize(), &m_Layout);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: CreateInputLayout failed", L"Error", MB_OK);
		return false;
	}

	//
	CD3D11_BUFFER_DESC matDesc = {};
	ZeroMemory(&matDesc, sizeof(matDesc));
	matDesc.Usage = D3D11_USAGE_DEFAULT;
	matDesc.ByteWidth = sizeof(MaterialBufferData);
	matDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	hr = device->CreateBuffer(&matDesc, nullptr, &m_materialCBuffer);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Material: CreateBuffer (b2) failed", L"Error", MB_OK);
		return false;
	}


	return true;
}

void Material::Bind(ID3D11DeviceContext* context) const
{
	// bind shader pair + input layout
	context->IASetInputLayout(m_Layout.Get());
	context->VSSetShader(m_VS.Get(), nullptr, 0);
	context->PSSetShader(m_PS.Get(), nullptr, 0);

	// update and bind b2 (material data) PS only
	MaterialBufferData matData = {};
	matData.shininess = shininess;
	matData.specularIntensity = m_specularIntensity;
	matData.roughness = roughness;
	matData.roughnessShiny = roughnessShiny;
	matData.rimStrength = rimStrength;
	matData.hasNormalMap = hasNormalMap ? 1.0f : 0.0f;
	matData.hasSpecularMap = hasSpecularMap ? 1.0f : 0.0f;
	matData.reflectance = reflectance;
	matData.rimColorPower = { rimColor.x, rimColor.y, rimColor.z, rimPower };
	matData.rimSide = { rimFollowSun, rimLitSideOnly, metalDiffuse, 0.0f };
	matData.skinWrap = { skinWrap.x, skinWrap.y, skinWrap.z, skinAmount };
	matData.skinParams = { skinRoughness, skinNormalBlur, skinEnvScale, skinF0 };
	context->UpdateSubresource(m_materialCBuffer.Get(), 0, nullptr, &matData, 0, 0);
	context->PSSetConstantBuffers(2, 1, m_materialCBuffer.GetAddressOf());
	return;
}
void Material::DrawTuningUI()
{
	const char* models[] = { "Default (cloth / leather / bone)", "Skin", "Metal" };
	ImGui::TextDisabled("shading model: %s", models[(int)shadingModel]);
	switch (shadingModel)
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
	ImGui::SeparatorText("Rim light");
	ImGui::SliderFloat("Rim strength", &rimStrength, 0.0f, 3.0f);
	ImGui::ColorEdit3("Rim colour", &rimColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::SliderFloat("Rim width (power)", &rimPower, 1.0f, 12.0f);
	ImGui::SliderFloat("Rim follows the sun", &rimFollowSun, 0.0f, 1.0f);
	ImGui::SliderFloat("Rim on lit side only", &rimLitSideOnly, 0.0f, 1.0f);
	ImGui::Text("normal map: %s   specular map: %s", hasNormalMap ? "yes" : "no", hasSpecularMap ? "yes" : "no");
}
