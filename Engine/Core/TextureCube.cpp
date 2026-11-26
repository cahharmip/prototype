#include "TextureCube.h"
#include "../Library/stb_image.h"

bool TextureCube::Load(ID3D11Device* device, const std::string faces[6])
{
	unsigned char* pixelData[6] = {};
	int width = 0, height = 0, channels = 0;

	for (int i = 0; i < 6; i++)
	{
		pixelData[i] = stbi_load(faces[i].c_str(), &width, &height, &channels, 4);
		if (!pixelData[i])
		{
			for (int j = 0; j < i; j++) stbi_image_free(pixelData[j]);
			MessageBox(nullptr, L"TextureCube: failed to load a face", L"Error", MB_OK);
			return false;
		}
	}

	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 0; // R05: full chain: rough surfaces reflect a blurred sky (higher mip)
	desc.ArraySize = 6;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; // R01 linear workflow: decoded to linear light on sample
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; // GenerateMips needs render target
	desc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | D3D11_RESOURCE_MISC_GENERATE_MIPS;

	D3D11_SUBRESOURCE_DATA data[6] = {};
	for (int i = 0; i < 6; i++)
	{
		data[i].pSysMem = pixelData[i];
		data[i].SysMemPitch = width * 4;
	}

	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	HRESULT hr = device->CreateTexture2D(&desc, nullptr, &texture); // no initial data: it can't fill every mip
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
	device->GetImmediateContext(&context);
	if (SUCCEEDED(hr))
	{
		D3D11_TEXTURE2D_DESC made;
		texture->GetDesc(&made);
		for (int i = 0; i < 6; i++)
			context->UpdateSubresource(texture.Get(), D3D11CalcSubresource(0, i, made.MipLevels), nullptr, data[i].pSysMem, data[i].SysMemPitch, 0);
	}

	for (int i = 0; i < 6; i++) stbi_image_free(pixelData[i]);

	if (FAILED(hr))
	{
		MessageBox(nullptr, L"TextureCube: Create Texture2D failed", L"Error", MB_OK);
		return false;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = desc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
	srvDesc.TextureCube.MostDetailedMip = 0;
	srvDesc.TextureCube.MipLevels = (UINT)-1;

	hr = device->CreateShaderResourceView(texture.Get(), &srvDesc, &m_srv);
	if (SUCCEEDED(hr)) context->GenerateMips(m_srv.Get());
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"TextureCube: Create SRV failed", L"Error", MB_OK);
		return false;
	}

	D3D11_SAMPLER_DESC sampDesc = {};
	sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	hr = device->CreateSamplerState(&sampDesc, &m_sampler);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"TextureCube: Create Sampler failed", L"Error", MB_OK);
		return false;
	}

	return true;
}

void TextureCube::Bind(ID3D11DeviceContext* context, UINT slot) const
{
	context->PSSetShaderResources(slot, 1, m_srv.GetAddressOf());
	context->PSSetSamplers(slot, 1, m_sampler.GetAddressOf());
}
