#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8
#include "../Library/stb_image.h"
#include "Texture.h"

bool Texture::Load(ID3D11Device* device, const std::string& filepath, bool srgb)
{
	int width, height, channels;
	unsigned char* pixels = stbi_load(filepath.c_str(), &width, &height, &channels, 4);
	if (!pixels) return false;

	bool status = UploadPixels(device, pixels, width, height, srgb);
	stbi_image_free(pixels);

	return status;
}

bool Texture::LoadFromMemory(ID3D11Device* device, const unsigned char* data, int size)
{
	int width, height, channels;
	unsigned char* pixels = stbi_load_from_memory(data, size, &width, &height, &channels, 4);
	if (!pixels) return false;
	bool status = UploadPixels(device, pixels, width, height);
	stbi_image_free(pixels);
	return status;
}

void Texture::Bind(ID3D11DeviceContext* context, UINT slot) const
{
	context->PSSetShaderResources(slot, 1, m_srv.GetAddressOf());
	context->PSSetSamplers(slot, 1, m_sampler.GetAddressOf());
}

bool Texture::UploadPixels(ID3D11Device* device, const unsigned char* pixels, int width, int height, bool srgb)
{
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 0;
	desc.ArraySize = 1;
	desc.Format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	HRESULT hr = device->CreateTexture2D(&desc, nullptr, &texture);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Texture 2D on GPU Failed", L"Error", MB_OK);
		return false;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = desc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MostDetailedMip = 0;
	srvDesc.Texture2D.MipLevels = (UINT)-1;
	hr = device->CreateShaderResourceView(texture.Get(), &srvDesc, &m_srv);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Shader Resource View Failed", L"Error", MB_OK);
		return false;
	}

	Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
	device->GetImmediateContext(&context);
	context->UpdateSubresource(texture.Get(), 0, nullptr, pixels, width * 4, 0);
	context->GenerateMips(m_srv.Get());

	D3D11_SAMPLER_DESC sampDesc = {};
	sampDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	sampDesc.MaxAnisotropy = 8;
	sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	hr = device->CreateSamplerState(&sampDesc, &m_sampler);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Sampler State Failed", L"Error", MB_OK);
		return false;
	}

	return true;
}
